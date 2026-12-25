//
// Created by xiao on 3/9/26.
//

#include "brick/smt/solvers/z3_solver.h"

#include "brick/ir/constant.h"
#include "brick/ir/exprs.h"
#include "brick/ir/function.h"
#include "brick/ir/literals.h"
#include "brick/ir/types.h"
#include "fmt/format.h"
#include "z3_fpa.h"

namespace brick {

namespace {
// Returns true if `ptr` traces back to an alloca through GEPs. Memory reached
// through a function argument pointer is not modeled by the solver yet.
bool IsAllocaBased(const Value* ptr) {
  while (ptr != nullptr) {
    if (dynamic_cast<const AllocaExpr*>(ptr) != nullptr) return true;
    const auto* gep = dynamic_cast<const GetElemPtrExpr*>(ptr);
    if (gep == nullptr) return false;
    ptr = gep->GetPointer();
  }
  return false;
}
}  // namespace

z3::context& Z3Solver::GetCtx() {
  static z3::context ctx;
  return ctx;
}

Z3Solver::Z3Solver() : solver_(GetCtx()) { active_defs_.emplace_back(); }

void Z3Solver::EncodeNonPhi(const Expr* expr) {
  auto& ctx = solver_.ctx();
  z3::expr formula(ctx);

  switch (expr->GetKind()) {
    case Expr::Kind::kArith:
      formula = Encode(dynamic_cast<const ArithExpr*>(expr));
      break;
    case Expr::Kind::kCmp:
      formula = Encode(dynamic_cast<const CmpExpr*>(expr));
      break;
    case Expr::Kind::kCast:
      formula = Encode(dynamic_cast<const CastExpr*>(expr));
      break;
    case Expr::Kind::kAlloca:
      formula = Encode(dynamic_cast<const AllocaExpr*>(expr));
      break;
    case Expr::Kind::kLoad: {
      const auto load = dynamic_cast<const LoadExpr*>(expr);
      if (!IsAllocaBased(load->GetPointer())) {
        // The pointer escapes through a function argument; treat the loaded
        // value as unconstrained instead of failing the whole analysis.
        AddVariable(expr);
        return;
      }
      formula = Encode(load);
      break;
    }
    case Expr::Kind::kStore: {
      const auto store = dynamic_cast<const StoreExpr*>(expr);
      if (!IsAllocaBased(store->GetPointer())) {
        // Not modeled yet: memory reached through an argument pointer.
        return;
      }
      std::tie(expr, formula) = Encode(store);
      break;
    }
    case Expr::Kind::kGetElemPtr:
      return;
    case Expr::Kind::kCall:
      formula = Encode(dynamic_cast<const CallExpr*>(expr));
      break;
    case Expr::Kind::kCache:
      Encode(dynamic_cast<const CacheExpr*>(expr));
      return;
    case Expr::Kind::kReadCache:
      assert(cached_value_.has_value());
      formula = cached_value_.value();
      cached_value_ = std::nullopt;
      break;
    default:
      throw std::runtime_error(
          fmt::format("Unsupported IR encoding: {}", typeid(*expr).name()));
  }

  active_formulae_[expr].emplace_back(formula);
  const bool success = active_defs_.back().emplace(expr).second;
  assert(success);
}

void Z3Solver::Encode(const CacheExpr* cache) {
  // assert(!cached_value_.has_value());
  cached_value_ = EncodeOperand(cache->GetCachedValue());
}

void Z3Solver::EncodePhi(const PhiExpr* phi, const BasicBlock* bb) {
  auto const incoming_value = phi->GetIncomingValue(bb);
  assert(incoming_value.has_value());
  active_formulae_[phi].emplace_back(EncodeOperand(*incoming_value));
  const bool success = active_defs_.back().emplace(phi).second;
  assert(success);
}

Solver::Result Z3Solver::Check() {
  // std::cout << solver_ << std::endl;
  switch (solver_.check()) {
    case z3::check_result::unsat:
      return kUnsat;
    case z3::check_result::sat:
      return kSat;
    default:
      break;
  }
  return kUnknown;
}

void Z3Solver::AddVariable(const Expr* expr) {
  using namespace std;
  auto& ctx = solver_.ctx();
  static unsigned num_vars = 0;
  // FIXME: efficiency?
  auto const type = expr->GetType();
  z3::expr var(ctx);
  if (auto const int_type = dynamic_cast<const IntegerType*>(type)) {
    var = ctx.bv_const(fmt::format("#{}", num_vars++).c_str(),
                       int_type->GetBitWidth());
  } else if (dynamic_cast<const FloatType*>(type)) {
    var = ctx.fpa_const(fmt::format("#{}", num_vars++).c_str(), 8, 24);
  } else if (dynamic_cast<const DoubleType*>(type)) {
    var = ctx.fpa_const(fmt::format("#{}", num_vars++).c_str(), 11, 53);
  } else
    assert(0);
  active_formulae_[expr].emplace_back(var);
  vars_.emplace(expr);
  const bool success = active_defs_.back().emplace(expr).second;
  assert(success);
}

void Z3Solver::AddConstr(const CmpExpr& cmp) { solver_.add(Encode(&cmp)); }

void Z3Solver::Push() {
  solver_.push();
  active_defs_.emplace_back();
}

void Z3Solver::Pop() {
  solver_.pop();
  for (auto expr : active_defs_.back()) {
    active_formulae_.at(expr).pop_back();
  }
  active_defs_.pop_back();
}

void Z3Solver::Advance(const unsigned n) {
  assert(n <= inactive_defs_.size());
  for (unsigned i = 0; i < n; i++) {
    for (auto expr : inactive_defs_.back()) {
      active_formulae_[expr].emplace_back(inactive_formulae_.at(expr).back());
      inactive_formulae_.at(expr).pop_back();
    }
    active_defs_.emplace_back(inactive_defs_.back());
    inactive_defs_.pop_back();
  }
}

void Z3Solver::Rewind(const unsigned n) {
  assert(n < active_defs_.size());
  for (unsigned i = 0; i < n; i++) {
    for (auto expr : active_defs_.back()) {
      inactive_formulae_[expr].emplace_back(active_formulae_.at(expr).back());
      active_formulae_.at(expr).pop_back();
    }
    inactive_defs_.emplace_back(active_defs_.back());
    active_defs_.pop_back();
  }
}

z3::expr Z3Solver::Encode(const Literal* literal) const {
  auto& ctx = solver_.ctx();
  z3::expr formula(ctx);
  if (const auto integer = dynamic_cast<const Integer*>(literal)) {
    uint64_t const value = integer->GetValue();
    if (unsigned const bitwidth = integer->GetBitWidth(); bitwidth == 1) {
      formula = ctx.bool_val(value == 1);
    } else
      formula = ctx.bv_val(value, bitwidth);
  } else if (auto const flt = dynamic_cast<const Float*>(literal)) {
    formula = ctx.fpa_val(flt->GetValue());
  } else if (auto const dbl = dynamic_cast<const Double*>(literal)) {
    formula = ctx.fpa_val(dbl->GetValue());
  } else {
    assert(false && "Unsupported constant type");
  }
  return formula;
}

z3::expr Z3Solver::Encode(const ArithExpr* arith) const {
  z3::expr const lhs = EncodeOperand(arith->GetLhs());
  z3::expr const rhs = EncodeOperand(arith->GetRhs());

  auto& ctx = solver_.ctx();
  z3::expr result(ctx);

  switch (arith->GetOpcode()) {
    case ArithExpr::Opcode::kAdd:
    case ArithExpr::Opcode::kFAdd:
      result = lhs + rhs;
      break;
    case ArithExpr::Opcode::kSub:
    case ArithExpr::Opcode::kFSub:
      result = lhs - rhs;
      break;
    case ArithExpr::Opcode::kMul:
    case ArithExpr::Opcode::kFMul:
      result = lhs * rhs;
      break;
    case ArithExpr::Opcode::kSDiv:
    case ArithExpr::Opcode::kUDiv:
    case ArithExpr::Opcode::kFDiv:
      result = lhs / rhs;
      break;
    case ArithExpr::Opcode::kSRem:
      result = z3::srem(lhs, rhs);
      break;
    case ArithExpr::Opcode::kURem:
      result = z3::urem(lhs, rhs);
      break;
    case ArithExpr::Opcode::kFRem:
      result = z3::to_expr(lhs.ctx(), Z3_mk_fpa_rem(lhs.ctx(), lhs, rhs));
      break;
    case ArithExpr::Opcode::kShl:
      result = z3::shl(lhs, rhs);
      break;
    case ArithExpr::Opcode::kLShr:
      result = z3::lshr(lhs, rhs);
      break;
    case ArithExpr::Opcode::kAShr:
      result = z3::ashr(lhs, rhs);
      break;
    case ArithExpr::Opcode::kAnd:
      result = lhs & rhs;
      break;
    case ArithExpr::Opcode::kOr:
      result = lhs | rhs;
      break;
    case ArithExpr::Opcode::kXor:
      result = lhs ^ rhs;
      break;
    default:
      assert(false && "Unsupported ArithExpr z3 encoding");
  }
  return result;
}

z3::expr Z3Solver::EncodeOperand(const Value* operand) const {
  auto& ctx = solver_.ctx();
  z3::expr formula(ctx);

  if (auto const constant = dynamic_cast<const Constant*>(operand)) {
    if (auto const literal = dynamic_cast<const Literal*>(constant)) {
      formula = Encode(literal);
    } else {
      assert(0);
    }
  } else if (auto const expr = dynamic_cast<const Expr*>(operand)) {
    // std::cout << expr->ToString({}) << std::endl;
    assert(active_formulae_.contains(expr));
    assert(!active_formulae_.at(expr).empty());
    formula = active_formulae_.at(expr).back();
  } else
    assert(0);
  return formula;
}

z3::expr Z3Solver::Encode(const CmpExpr* cmp) const {
  auto& ctx = solver_.ctx();
  z3::expr result(ctx);

  switch (auto const op_type = cmp->GetLhs()->GetType(); op_type->GetKind()) {
    case Type::Kind::kInteger:
      result = EncodeICmp(cmp);
      break;
    case Type::Kind::kFloat:
    case Type::Kind::kDouble:
      result = EncodeFCmp(cmp);
      break;
    default:
      assert(false);
  }

  return result;
}

z3::expr Z3Solver::EncodeICmp(const CmpExpr* cmp) const {
  z3::expr const lhs = EncodeOperand(cmp->GetLhs());
  z3::expr const rhs = EncodeOperand(cmp->GetRhs());

  auto& ctx = solver_.ctx();
  z3::expr result(ctx);
  // TODO: signed and unsigned comparison?
  switch (cmp->GetPredicate()) {
    case CmpExpr::kICmpEq:
      result = lhs == rhs;
      break;
    case CmpExpr::kICmpNe:
      result = lhs != rhs;
      break;
    case CmpExpr::kICmpSGt:
      result = z3::sgt(lhs, rhs);
      break;
    case CmpExpr::kICmpSGe:
      result = z3::sge(lhs, rhs);
      break;
    case CmpExpr::kICmpSLt:
      result = z3::slt(lhs, rhs);
      break;
    case CmpExpr::kICmpSLe:
      result = z3::sle(lhs, rhs);
      break;
    case CmpExpr::kICmpUGt:
      result = z3::ugt(lhs, rhs);
      break;
    case CmpExpr::kICmpUGe:
      result = z3::uge(lhs, rhs);
      break;
    case CmpExpr::kICmpULt:
      result = z3::ult(lhs, rhs);
      break;
    case CmpExpr::kICmpULe:
      result = z3::ule(lhs, rhs);
      break;
    default:
      assert(false && "Unsupported CmpExpr z3 encoding for now");
  }

  return result;
}

z3::expr Z3Solver::EncodeFCmp(const CmpExpr* cmp) const {
  z3::expr const lhs = EncodeOperand(cmp->GetLhs());
  z3::expr const rhs = EncodeOperand(cmp->GetRhs());

  // Part 1: for unorder
  const z3::expr lhs_is_nan = lhs.mk_is_nan();
  const z3::expr rhs_is_nan = rhs.mk_is_nan();

  // Part 2: for order
  const z3::expr lhs_not_nan = !lhs_is_nan;
  const z3::expr rhs_not_nan = !rhs_is_nan;

  auto& ctx = solver_.ctx();
  z3::expr result(ctx);
  switch (cmp->GetPredicate()) {
    case CmpExpr::Predicate::kFCmpUno:
      result = lhs_is_nan || rhs_is_nan;
      break;

    case CmpExpr::Predicate::kFCmpOrd:
    case CmpExpr::Predicate::kFCmpOEq:
    case CmpExpr::Predicate::kFCmpONe:
    case CmpExpr::Predicate::kFCmpOGt:
    case CmpExpr::Predicate::kFCmpOGe:
    case CmpExpr::Predicate::kFCmpOLt:
    case CmpExpr::Predicate::kFCmpOLe:
      result = lhs_not_nan && rhs_not_nan;
      break;

    case CmpExpr::Predicate::kFCmpUEq:
    case CmpExpr::Predicate::kFCmpUNe:
    case CmpExpr::Predicate::kFCmpUGt:
    case CmpExpr::Predicate::kFCmpUGe:
    case CmpExpr::Predicate::kFCmpULt:
    case CmpExpr::Predicate::kFCmpULe:
      result = lhs_is_nan || rhs_is_nan;
      break;

    default:
      assert(0);
  }

  switch (cmp->GetPredicate()) {
    case CmpExpr::Predicate::kFCmpOrd:
    case CmpExpr::Predicate::kFCmpUno:
      // TODO: do nothing
      break;

    case CmpExpr::Predicate::kFCmpOEq:
      result = result && lhs == rhs;
      break;
    case CmpExpr::Predicate::kFCmpONe:
      result = result && lhs != rhs;
      break;
    case CmpExpr::Predicate::kFCmpOGt:
      result = result && lhs > rhs;
      break;
    case CmpExpr::Predicate::kFCmpOGe:
      result = result && lhs >= rhs;
      break;
    case CmpExpr::Predicate::kFCmpOLt:
      result = result && lhs < rhs;
      break;
    case CmpExpr::Predicate::kFCmpOLe:
      result = result && lhs <= rhs;
      break;

    case CmpExpr::Predicate::kFCmpUEq:
      result = result || lhs == rhs;
      break;
    case CmpExpr::Predicate::kFCmpUNe:
      result = result || lhs != rhs;
      break;
    case CmpExpr::Predicate::kFCmpUGt:
      result = result || lhs > rhs;
      break;
    case CmpExpr::Predicate::kFCmpUGe:
      result = result || lhs >= rhs;
      break;
    case CmpExpr::Predicate::kFCmpULt:
      result = result || lhs < rhs;
      break;
    case CmpExpr::Predicate::kFCmpULe:
      result = result || lhs <= rhs;
      break;

    default:
      assert(0);
  }

  return result;
}

// FIXME: an ad hoc solution, maybe native functions are needed in brick
z3::expr Z3Solver::Encode(const CallExpr* call) const {
  if (const auto callee = call->GetCallee();
      callee->GetName() == "llvm.fabs.f32") {
    const auto arg = call->GetArg(0).value();
    return z3::abs(EncodeOperand(arg));
  }
  throw std::runtime_error("");
}

z3::expr Z3Solver::Encode(const CastExpr* cast) const {
  auto& ctx = solver_.ctx();
  z3::expr result(ctx);

  auto src = EncodeOperand(cast->GetSource());
  if (src.is_bool()) {
    src = z3::ite(src, ctx.bv_val(1, 1), ctx.bv_val(0, 1));
  }
  z3::sort dest_sort(ctx);
  auto rm = ctx.fpa_rounding_mode();
  // std::cout << src << std::endl;
  switch (cast->GetCastKind()) {
    case kZExt: {
      auto const src_type =
          dynamic_cast<const IntegerType*>(cast->GetSrcType());
      auto const dest_type =
          dynamic_cast<const IntegerType*>(cast->GetDestType());
      assert(src_type && dest_type);
      assert(src_type->GetBitWidth() < dest_type->GetBitWidth());
      result =
          z3::zext(src, dest_type->GetBitWidth() - src_type->GetBitWidth());
    } break;
    case kSExt: {
      auto const src_type =
          dynamic_cast<const IntegerType*>(cast->GetSrcType());
      auto const dest_type =
          dynamic_cast<const IntegerType*>(cast->GetDestType());
      assert(src_type && dest_type);
      assert(src_type->GetBitWidth() < dest_type->GetBitWidth());
      result =
          z3::sext(src, dest_type->GetBitWidth() - src_type->GetBitWidth());
    } break;
    case kFPToUI:
      result = fpa_to_ubv(
          src,
          dynamic_cast<const IntegerType*>(cast->GetDestType())->GetBitWidth());
      break;
    case kFPToSI:
      result = fpa_to_sbv(
          src,
          dynamic_cast<const IntegerType*>(cast->GetDestType())->GetBitWidth());
      break;
    case kFPExt:
      assert(src.is_fpa());
      switch (cast->GetType()->GetKind()) {
        case Type::Kind::kFloat:
          dest_sort = ctx.fpa_sort(8, 24);
          break;
        case Type::Kind::kDouble:
          ctx.fpa_sort(11, 53);
          break;
        default:
          assert(0);
          break;
      }
      result = z3::fpa_to_fpa(src, dest_sort);
      break;
    default:
      assert(0);
  }
  return result;
}

z3::expr Z3Solver::Encode(const AllocaExpr* alloca) {
  auto& ctx = solver_.ctx();

  std::pair<const Type*, size_t> flat_arr_type = {alloca->GetAllocatedType(),
                                                  1u};
  if (const auto arr_type =
          dynamic_cast<const ArrayType*>(flat_arr_type.first)) {
    flat_arr_type = arr_type->Flatten();
  }

  const z3::sort domain = ctx.bv_sort(64);
  z3::sort range(ctx);
  auto base_type = flat_arr_type.first;
  if (const auto int_type = dynamic_cast<const IntegerType*>(base_type)) {
    range = ctx.bv_sort(int_type->GetBitWidth());
  } else if (dynamic_cast<const FloatType*>(base_type)) {
    range = ctx.fpa_sort(8, 24);
  } else if (dynamic_cast<const DoubleType*>(base_type)) {
    range = ctx.fpa_sort(11, 53);
  } else {
    assert(0);
  }
  assert(range);

  std::variant<size_t, z3::expr> size;
  if (const auto int_size = dynamic_cast<const Integer*>(alloca->GetSize())) {
    size = flat_arr_type.second * int_size->GetValue();
  } else if (const auto expr_size =
                 dynamic_cast<const Expr*>(alloca->GetSize())) {
    size = active_formulae_.at(expr_size).back() *
           ctx.bv_val(static_cast<uint64_t>(flat_arr_type.second), 64);
  } else {
    assert(0);
  }
  const auto success =
      alloca_to_mem_type_.try_emplace(alloca, std::pair{base_type, size})
          .second;
  assert(success);

  return ctx.constant(fmt::format("a{}", alloca_to_mem_type_.size()).c_str(),
                      ctx.array_sort(domain, range));
}

std::pair<const AllocaExpr*, z3::expr> Z3Solver::Encode(
    const StoreExpr* store) const {
  const auto value = store->GetValue();
  const AllocaExpr* base_ptr = nullptr;
  auto& ctx = solver_.ctx();
  z3::expr flat_index(ctx);
  if (base_ptr = dynamic_cast<const AllocaExpr*>(store->GetPointer());
      base_ptr) {
    assert(value->GetType()->Equals(*alloca_to_mem_type_.at(base_ptr).first));
    flat_index = ctx.bv_val(0, 64);
  } else if (const auto gep =
                 dynamic_cast<const GetElemPtrExpr*>(store->GetPointer())) {
    std::tie(base_ptr, flat_index) = FlattenGetElemPtrExpr(gep);
  } else {
    assert(0);
  }
  z3::expr formula(ctx);
  if (auto const literal = dynamic_cast<const Literal*>(value)) {
    if (auto const integer = dynamic_cast<const Integer*>(literal)) {
      formula =
          z3::store(active_formulae_.at(base_ptr).back(), flat_index,
                    ctx.bv_val(integer->GetValue(), integer->GetBitWidth()));
    } else if (auto const flt = dynamic_cast<const Float*>(literal)) {
      formula = z3::store(active_formulae_.at(base_ptr).back(), flat_index,
                          ctx.fpa_val(flt->GetValue()));
    } else if (auto const dbl = dynamic_cast<const Double*>(literal)) {
      formula = z3::store(active_formulae_.at(base_ptr).back(), flat_index,
                          ctx.fpa_val(dbl->GetValue()));
    } else {
      assert(0);
    }
  } else if (const auto expr = dynamic_cast<const Expr*>(value)) {
    formula = z3::store(active_formulae_.at(base_ptr).back(), flat_index,
                        active_formulae_.at(expr).back());
  } else {
    assert(0);
  }
  return {base_ptr, formula};
}

z3::expr Z3Solver::Encode(const LoadExpr* load) const {
  const AllocaExpr* base_ptr = nullptr;
  auto& ctx = solver_.ctx();
  z3::expr flat_index(ctx);
  if (base_ptr = dynamic_cast<const AllocaExpr*>(load->GetPointer());
      base_ptr) {
    assert(load->GetType()->Equals(*alloca_to_mem_type_.at(base_ptr).first));
    flat_index = ctx.bv_val(0, 64);
  } else if (const auto gep =
                 dynamic_cast<const GetElemPtrExpr*>(load->GetPointer())) {
    std::tie(base_ptr, flat_index) = FlattenGetElemPtrExpr(gep);
  } else {
    assert(0);
  }
  assert(base_ptr);
  return z3::select(active_formulae_.at(base_ptr).back(), flat_index);
}

std::pair<const AllocaExpr*, z3::expr> Z3Solver::FlattenGetElemPtrExpr(
    const GetElemPtrExpr* gep) const {
  const auto base_ptr = dynamic_cast<const AllocaExpr*>(gep->GetPointer());
  assert(base_ptr);
  const auto base_type = alloca_to_mem_type_.at(base_ptr).first;
  auto& ctx = solver_.ctx();
  z3::expr flat_index = ctx.bv_val(0, 64);

  auto elem_type = gep->GetElemType();
  for (const auto idx : gep->Indices()) {
    assert(elem_type);
    std::pair<const Type*, size_t> flat_type = {elem_type, 1};

    if (const auto arr_type = dynamic_cast<const ArrayType*>(elem_type)) {
      flat_type = arr_type->Flatten();
      elem_type = arr_type->GetElemType();
    } else {
      elem_type = nullptr;
    }

    if (const auto base_int_type =
            dynamic_cast<const IntegerType*>(base_type)) {
      const auto flat_elem_int_type =
          dynamic_cast<const IntegerType*>(flat_type.first);
      assert(flat_elem_int_type);

      if (!base_int_type->Equals(*flat_elem_int_type)) {
        const size_t ratio =
            base_int_type->GetBitWidth() / flat_elem_int_type->GetBitWidth();
        assert(ratio > 0);
        assert(base_int_type->GetBitWidth() %
                   flat_elem_int_type->GetBitWidth() ==
               0);

        assert(flat_type.second % ratio == 0);
        flat_type.second /= ratio;
        assert(flat_type.second > 0);

        flat_type.first = base_int_type;
      }
    }
    // std::cout << base_type->ToString() << " " << flat_type.first->ToString()
    //           << std::endl;
    assert(base_type->Equals(*flat_type.first));

    z3::expr i(ctx);
    if (const auto integer = dynamic_cast<const Integer*>(idx)) {
      assert(64 == integer->GetBitWidth());
      i = ctx.bv_val(integer->GetValue(), 64);
    } else if (const auto expr = dynamic_cast<const Expr*>(idx)) {
      i = active_formulae_.at(expr).back();
    } else
      assert(0);
    flat_index = flat_index +
                 ctx.bv_val(static_cast<uint64_t>(flat_type.second), 64) * i;
  }
  return {base_ptr, flat_index};
}

absl::flat_hash_map<const Expr*, std::vector<const Literal*>> Z3Solver::GetSol()
    const {
  const auto model = solver_.get_model();
  // std::cout << solver_ << std::endl;
  // std::cout << model << std::endl;
  absl::flat_hash_map<const Expr*, std::vector<const Literal*>> sol;
  for (auto var : vars_) {
    std::vector<const Literal*> values;
    if (active_formulae_.contains(var) && !active_formulae_.at(var).empty()) {
      assert(!inactive_formulae_.contains(var) ||
             inactive_formulae_.at(var).empty());
      for (auto& e : active_formulae_.at(var)) {
        values.emplace_back(ConvertZ3Value(model.eval(e)));
      }
    } else {
      assert(inactive_formulae_.contains(var) &&
             !inactive_formulae_.at(var).empty());
      for (auto& e : inactive_formulae_.at(var) | std::views::reverse) {
        values.emplace_back(ConvertZ3Value(model.eval(e)));
      }
    }
    sol.emplace(var, values);
  }
  return sol;
}

const Literal* Z3Solver::ConvertZ3Value(const z3::expr& e) const {
  const auto& ctx = solver_.ctx();
  if (e.is_bv()) {
    const auto bw = e.get_sort().bv_size();
    if (e.is_numeral()) {
      const auto value = e.get_numeral_uint64();
      return Integer::Get(IntegerType::Get(bw), value);
    }
    if (e.is_const()) {
      return Integer::Get(IntegerType::Get(bw), 0);
    }
  }
  if (e.is_fpa()) {
    auto const sbits = e.get_sort().fpa_sbits();
    auto const ebits = e.get_sort().fpa_ebits();

    double value = 0.;
    if (Z3_fpa_is_numeral(ctx, e)) {
      value = Z3_get_numeral_double(ctx, e);
    }
    if (ebits == 8 && sbits == 24) {
      return Float::Get(static_cast<float>(value));
    }
    if (ebits == 11 && sbits == 53) {
      return Double::Get(value);
    }
  }
  assert(0);
}

}  // namespace brick
