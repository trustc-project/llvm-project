//
// Created by xiao on 3/9/26.
//

#ifndef BRICK_SMT_SOLVERS_Z3_SOLVER_H_
#define BRICK_SMT_SOLVERS_Z3_SOLVER_H_

#include <deque>

#include "absl/container/flat_hash_map.h"
#include "absl/container/flat_hash_set.h"
#include "brick/smt/solver.h"
#include "z3++.h"

namespace brick {
class GetElemPtrExpr;

class AllocaExpr;
class StoreExpr;
class LoadExpr;
class ArithExpr;
class CastExpr;
class Constant;
class CallExpr;
class CacheExpr;
class ReadCacheExpr;
class Value;
class Literal;
class Type;

class Z3Solver : public Solver {
 public:
  Z3Solver();
  void EncodeNonPhi(const Expr*) override;
  void EncodePhi(const PhiExpr*, const BasicBlock*) override;
  Result Check() override;
  void AddVariable(const Expr*) override;
  void AddConstr(const CmpExpr& cmp) override;
  void Push() override;
  void Advance(unsigned) override;
  void Rewind(unsigned) override;
  void Pop() override;
  [[nodiscard]] absl::flat_hash_map<const Expr*, std::vector<const Literal*>>
  GetSol() const override;

 private:
  static z3::context& GetCtx();
  z3::solver solver_;

  [[nodiscard]] const Literal* ConvertZ3Value(const z3::expr&) const;

  z3::expr Encode(const Literal*) const;
  z3::expr Encode(const ArithExpr*) const;
  z3::expr Encode(const CastExpr*) const;
  z3::expr Encode(const CmpExpr*) const;
  z3::expr EncodeICmp(const CmpExpr*) const;
  z3::expr EncodeFCmp(const CmpExpr*) const;
  z3::expr Encode(const CallExpr*) const;
  void Encode(const CacheExpr*);
  z3::expr Encode(const AllocaExpr*);
  std::pair<const AllocaExpr*, z3::expr> Encode(const StoreExpr*) const;
  z3::expr Encode(const LoadExpr*) const;
  std::pair<const AllocaExpr*, z3::expr> FlattenGetElemPtrExpr(
      const GetElemPtrExpr*) const;

  z3::expr EncodeOperand(const Value*) const;

  std::deque<absl::flat_hash_set<const Expr*>> active_defs_;
  std::deque<absl::flat_hash_set<const Expr*>> inactive_defs_;
  absl::flat_hash_map<const Expr*, std::deque<z3::expr>> active_formulae_;
  absl::flat_hash_map<const Expr*, std::deque<z3::expr>> inactive_formulae_;
  // TODO: 内存大小
  absl::flat_hash_map<const AllocaExpr*,
                      std::pair<const Type*, std::variant<size_t, z3::expr>>>
      alloca_to_mem_type_;
  std::optional<z3::expr> cached_value_ = std::nullopt;
  absl::flat_hash_set<const Expr*> vars_;
};

}  // namespace brick

#endif  // BRICK_SMT_SOLVERS_Z3_SOLVER_H_
