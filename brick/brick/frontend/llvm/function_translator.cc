//
// Created by xiaoguo on 11/6/25.
//

#include "brick/frontend/llvm/function_translator.h"

#include "brick/frontend/llvm/converter.h"
#include "brick/frontend/llvm/instr_translator.h"
#include "brick/frontend/llvm/utils.h"
#include "brick/ir/basic_block.h"
#include "brick/ir/exprs.h"
#include "brick/ir/function.h"
#include "brick/ir/literals/integer.h"
#include "brick/ir/metadata.h"
#include "llvm/IR/DebugInfoMetadata.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/InstIterator.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/Module.h"

namespace brick {

Function *FunctionTranslator::Declare(const llvm::Function &llvm_fn) {
  using namespace std;
  using namespace llvm;

  vector<DeclExpr *> parameters;
  for (auto &llvm_arg : llvm_fn.args()) {
    auto param = new DeclExpr(Converter::Convert(llvm_arg.getType()));
    parameters.emplace_back(param);
  }

  return new Function(Converter::Convert(llvm_fn.getReturnType()),
                      llvm_fn.getName().str(), parameters);
}

void FunctionTranslator::Define(
    llvm::Function &llvm_fn,
    const absl::flat_hash_map<const llvm::GlobalVariable *, GlobalVariable *>
        &global_map,
    const absl::flat_hash_map<const llvm::Function *, Function *> &function_map,
    Metadata &metadata) {
  using namespace std;
  using namespace llvm;

  if (llvm_fn.isDeclaration()) return;

  auto const fn = function_map.at(&llvm_fn);

  auto const bb_head_map = AllocateBasicBlocks(llvm_fn);
  auto bb_tail_map = bb_head_map;
  for (const auto bb : bb_head_map | views::values) {
    fn->AddBasicBlock(bb);
  }

  auto local_var_map = InitLocalVarMap(llvm_fn, *fn);

  InstrTranslator const translator(global_map, function_map);

  absl::flat_hash_set<const PHINode *> phi_nodes;

  for (const auto &llvm_bb : llvm_fn) {
    auto bb = bb_head_map.at(&llvm_bb);
    // TODO: 更好地建模
    if (llvm_bb.getName().find("cleanup") != string::npos ||
        llvm_bb.getName().find("terminate") != string::npos) {
      continue;
    }
    for (auto &instr : llvm_bb) {
      // llvm.dbg.* calls carry metadata operands that have no brick IR
      // representation; they must not be translated as regular calls.
      if (const auto *call = dyn_cast<CallBase>(&instr)) {
        const auto *callee = call->getCalledFunction();
        if (callee && callee->getName().startswith("llvm.dbg.")) continue;
      }

      Expr *expr = nullptr;
      if (auto phi = dyn_cast<PHINode>(&instr)) {
        expr = new PhiExpr(Converter::Convert(phi->getType()));
        phi_nodes.emplace(phi);
      } else if (const auto call_base = dyn_cast<CallBase>(&instr)) {
        assert(isa<CallInst>(call_base) || isa<InvokeInst>(call_base));
        vector<Value *> args;
        for (auto &arg : call_base->args()) {
          args.emplace_back(translator.Map(arg, local_var_map));
        }

        if (auto called_fn = call_base->getCalledFunction()) {
          expr = new CallExpr(function_map.at(called_fn), args);
        } else {
          llvm::outs() << *call_base << "\n";
          llvm::outs() << call_base->getCalledFunction() << "\n";
          auto called_op = call_base->getCalledOperand();
          assert(called_op);
          assert(local_var_map.at(called_op)->GetType()->GetKind() ==
                 Type::Kind::kPointer);

          vector<Function *> candidate_callees;
          const auto callee_type =
              Converter::Convert(call_base->getFunctionType());

          // TODO: invalid functions included?
          for (const auto f : function_map | views::values) {
            if (f->GetFunctionType()->Equals(*callee_type)) {
              candidate_callees.emplace_back(f);
            }
          }

          auto phi_of_calls =
              new PhiExpr(Converter::Convert(call_base->getType()));
          auto new_tail = new BasicBlock();
          fn->AddBasicBlock(new_tail);
          for (auto candidate : candidate_callees) {
            auto aux_bb = new BasicBlock();
            auto call = new CallExpr(candidate, args);
            aux_bb->Append(call);
            fn->AddBasicBlock(aux_bb);
            fn->AddEdge(bb, aux_bb,
                        {CmpExpr(local_var_map.at(called_op), candidate,
                                 CmpExpr::kICmpEq)});

            fn->AddEdge(aux_bb, new_tail);
            phi_of_calls->AddIncomingValue(aux_bb, call);
          }
          bb_tail_map[&llvm_bb] = new_tail;
          bb = new_tail;
          expr = phi_of_calls;
        }
      } else {
        expr = translator.Translate(&instr, local_var_map);
      }

      if (expr) {
        local_var_map.try_emplace(&instr, expr);
        bb->Append(expr);
      }
    }
  }

  for (const auto llvm_phi : phi_nodes) {
    auto const phi = dynamic_cast<PhiExpr *>(local_var_map.at(llvm_phi));
    for (const auto llvm_pred : llvm_phi->blocks()) {
      phi->AddIncomingValue(
          bb_tail_map.at(llvm_pred),
          translator.Map(llvm_phi->getIncomingValueForBlock(llvm_pred),
                         local_var_map));
    }
  }

  for (auto &llvm_bb : llvm_fn) {
    const auto term = llvm_bb.getTerminator();
    assert(term);
    if (const auto br = dyn_cast<BranchInst>(term)) {
      if (br->isUnconditional()) {
        assert(1 == br->getNumSuccessors());
        fn->AddEdge(bb_tail_map.at(&llvm_bb),
                    bb_head_map.at(br->getSuccessor(0)));
      } else {
        assert(2 == br->getNumSuccessors());
        auto cond = translator.Map(br->getCondition(), local_var_map);
        fn->AddEdge(bb_tail_map.at(&llvm_bb),
                    bb_head_map.at(br->getSuccessor(0)),
                    {CmpExpr(cond, Integer::Get(IntegerType::Get(1), 1),
                             CmpExpr::kICmpEq)});
        fn->AddEdge(bb_tail_map.at(&llvm_bb),
                    bb_head_map.at(br->getSuccessor(1)),
                    {CmpExpr(cond, Integer::Get(IntegerType::Get(1), 0),
                             CmpExpr::kICmpEq)});
      }
    } else if (isa<ReturnInst>(term) || isa<UnreachableInst>(term) ||
               isa<ResumeInst>(term)) {
    } else if (const auto switch_instr = dyn_cast<SwitchInst>(term)) {
      const auto cond = local_var_map.at(switch_instr->getCondition());
      auto src = bb_tail_map.at(&llvm_bb);

      vector<CmpExpr> default_br_cond;
      for (auto &case_it : switch_instr->cases()) {
        // const auto val =
        // Integer::Get(IntegerType::Get(case_val->getBitWidth()),
        //                               *case_val->getValue().getRawData());
        const auto val = Converter::Convert(case_it.getCaseValue());

        fn->AddEdge(src, bb_head_map.at(case_it.getCaseSuccessor()),
                    {CmpExpr(cond, val, CmpExpr::kICmpEq)});

        default_br_cond.emplace_back(cond, val, CmpExpr::kICmpNe);
      }

      fn->AddEdge(src, bb_head_map.at(switch_instr->getDefaultDest()),
                  default_br_cond);

    } else if (const auto invoke = dyn_cast<InvokeInst>(term)) {
      // TODO: unwind dest?
      fn->AddEdge(bb_tail_map.at(&llvm_bb),
                  bb_head_map.at(invoke->getNormalDest()));
    } else {
      errs() << *term << "\n";
      assert(0);
    }
  }

  fn->SetEntry(bb_head_map.at(&llvm_fn.getEntryBlock()));

  // TODO: simplify this
  // metadata.SetFileName(fn, llvm_fn.getParent()->getSourceFileName());
  // for (auto &instr : instructions(llvm_fn)) {
  //   if (auto it = local_var_map.find(&instr); it != local_var_map.end()) {
  //     if (auto &dbg_loc = instr.getDebugLoc())
  //       metadata.SetLine(it->second, dbg_loc.getLine());
  //   }
  // }
  // for (auto &instr : instructions(llvm_fn)) {
  //   for (auto &record : instr.getDbgRecordRange()) {
  //     if (auto var_record = dyn_cast<DbgVariableRecord>(&record)) {
  //       if (auto it = local_var_map.find(var_record->getValue());
  //           it != local_var_map.end()) {
  //         auto di_local_var = var_record->getVariable();
  //         metadata.SetName(it->second, di_local_var->getName().str());

  //         // metadata.SetLine(it->second, di_local_var->getLine());

  //         // // outs() << *var_record->getValue() << " " <<
  //         // di_var->getName().str()
  //         //        << " " << di_var->getLine() << "\n";
  //       }
  //     }
  //   }
  // }
  metadata.SetFileName(fn, llvm_fn.getParent()->getSourceFileName());
  for (auto &bb : llvm_fn) {
    for (auto &instr : bb) {
      if (const auto &debug_loc = instr.getDebugLoc()) {
        if (auto it = local_var_map.find(&instr); it != local_var_map.end()) {
          metadata.SetLine(it->second, debug_loc->getLine());
        }
      }
    }
  }
}

absl::flat_hash_map<const llvm::BasicBlock *, BasicBlock *>
FunctionTranslator::AllocateBasicBlocks(const llvm::Function &fn) {
  using namespace std;
  absl::flat_hash_map<const llvm::BasicBlock *, BasicBlock *> bb_map;
  for (auto &bb : fn) {
    bb_map[&bb] = new BasicBlock();
  }
  return bb_map;
}

absl::flat_hash_map<const llvm::Value *, Expr *>
FunctionTranslator::InitLocalVarMap(const llvm::Function &llvm_fn,
                                    Function &fn) {
  using namespace std;
  absl::flat_hash_map<const llvm::Value *, Expr *> local_var_map;

  for (auto i = 0u; i < llvm_fn.arg_size(); ++i) {
    local_var_map.try_emplace(llvm_fn.getArg(i), fn.GetParameter(i).value());
  }
  return local_var_map;
}

}  // namespace brick
