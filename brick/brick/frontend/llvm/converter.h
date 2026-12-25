//
// Created by xiaoguo on 11/6/25.
//

#ifndef BRICK_FRONTEND_LLVM_CONVERTER_H_
#define BRICK_FRONTEND_LLVM_CONVERTER_H_

#include "absl/container/flat_hash_map.h"

namespace llvm {

class Type;
class IntegerType;
class ArrayType;
class StructType;
class FunctionType;

class Constant;
class ConstantData;
class ConstantDataSequential;
class ConstantInt;
class ConstantFP;
class GlobalVariable;
class Function;
class ConstantExpr;
class ConstantStruct;
class ConstantAggregateZero;
class GetElementPtrConstantExpr;

}  // namespace llvm

namespace brick {

class Type;
class Literal;
class ArrayType;
class StructType;
class FunctionType;

class Constant;
class Integer;
class Float;
class Double;
class Array;
class GlobalVariable;
class Function;
class Struct;
class IntegerType;

class Converter {
 public:
  static const Type* Convert(const llvm::Type*);
  static const IntegerType* Convert(const llvm::IntegerType*);
  static const ArrayType* Convert(const llvm::ArrayType*);
  static const StructType* Convert(const llvm::StructType*);
  static const FunctionType* Convert(const llvm::FunctionType*);

  static Constant* Convert(
      const llvm::Constant*,
      const absl::flat_hash_map<const llvm::GlobalVariable*, GlobalVariable*>&,
      const absl::flat_hash_map<const llvm::Function*, Function*>&);
  static Constant* Convert(
      const llvm::ConstantData*,
      const absl::flat_hash_map<const llvm::GlobalVariable*, GlobalVariable*>&,
      const absl::flat_hash_map<const llvm::Function*, Function*>&);
  static Constant* Convert(
      const llvm::ConstantDataSequential*,
      const absl::flat_hash_map<const llvm::GlobalVariable*, GlobalVariable*>&,
      const absl::flat_hash_map<const llvm::Function*, Function*>&);
  static Constant* Convert(const llvm::ConstantAggregateZero*);
  static Struct* Convert(
      const llvm::ConstantStruct*,
      const absl::flat_hash_map<const llvm::GlobalVariable*, GlobalVariable*>&,
      const absl::flat_hash_map<const llvm::Function*, Function*>&);

  static Integer* Convert(const llvm::ConstantInt*);
  static Float* ConvertFlt(const llvm::ConstantFP*);
  static Double* ConvertDbl(const llvm::ConstantFP*);
};

}  // namespace brick

#endif  // BRICK_FRONTEND_LLVM_CONVERTER_H_
