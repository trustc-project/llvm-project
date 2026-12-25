//
// Created by Xiao Guo on 2026/8/14.
//

#ifndef BRICK_IR_IR_VISITOR_H_
#define BRICK_IR_IR_VISITOR_H_

namespace brick {

class ReturnExpr;
class ArithExpr;
class AllocaExpr;
class CallExpr;
class CastExpr;
class CmpExpr;
class DeclExpr;
class ExtractValueExpr;
class GetElemPtrExpr;
class InsertValueExpr;
class LoadExpr;
class PhiExpr;
class SelectExpr;
class StoreExpr;
class CacheExpr;
class ReadCacheExpr;

class Function;
class Program;
class BasicBlock;

class IrVisitor {
 public:
  virtual ~IrVisitor() = default;
  virtual void Visit(const Program& prog);
  virtual void Visit(const Function& f);
  virtual void Visit(const BasicBlock& bb);
  virtual void Visit(const AllocaExpr&) {}
  virtual void Visit(const ArithExpr&) {}
  virtual void Visit(const CallExpr&) {}
  virtual void Visit(const CastExpr&) {}
  virtual void Visit(const CmpExpr&) {}
  virtual void Visit(const DeclExpr&) {}
  virtual void Visit(const ExtractValueExpr&) {}
  virtual void Visit(const GetElemPtrExpr&) {}
  virtual void Visit(const InsertValueExpr&) {}
  virtual void Visit(const LoadExpr&) {}
  virtual void Visit(const PhiExpr&) {}
  virtual void Visit(const SelectExpr&) {}
  virtual void Visit(const StoreExpr&) {}
  virtual void Visit(const ReturnExpr&) {}
  virtual void Visit(const CacheExpr&) {}
  virtual void Visit(const ReadCacheExpr&) {}
};

}  // namespace brick

#endif  // BRICK_IR_IR_VISITOR_H_
