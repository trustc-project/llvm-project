//
// Created by xiaoguo on 11/6/25.
//

#include "brick/frontend/llvm/converter.h"

#include "brick/ir/function.h"
#include "brick/ir/global_variable.h"
#include "brick/ir/literals.h"
#include "brick/ir/literals/null_pointer.h"
#include "brick/ir/types/array_type.h"
#include "brick/ir/types/struct_type.h"
#include "brick/ir/types/void_type.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/DerivedTypes.h"
#include "llvm/IR/GlobalVariable.h"
#include "llvm/IR/Instructions.h"

namespace brick {

const Type* Converter::Convert(const llvm::Type* llvm_type) {
  assert(llvm_type);
  const Type* type = nullptr;
  switch (llvm_type->getTypeID()) {
    case llvm::Type::VoidTyID:
      type = VoidType::Get();
      break;

    case llvm::Type::IntegerTyID:
      type = Convert(llvm::cast<const llvm::IntegerType>(llvm_type));
      break;

    case llvm::Type::FloatTyID:
      type = FloatType::Get();
      break;

    case llvm::Type::DoubleTyID:
      type = DoubleType::Get();
      break;

    case llvm::Type::PointerTyID:
      type = PointerType::Get();
      break;

    case llvm::Type::ArrayTyID:
      type = Convert(llvm::cast<const llvm::ArrayType>(llvm_type));
      break;

    case llvm::Type::StructTyID:
      type = Convert(llvm::cast<const llvm::StructType>(llvm_type));
      break;
    case llvm::Type::FunctionTyID:
      type = Convert(llvm::cast<const llvm::FunctionType>(llvm_type));
      break;

    default:
      llvm::errs() << *llvm_type << "\n";
      assert(false && "unsupported LLVM type");
  }
  assert(type);
  return type;
}

const IntegerType* Converter::Convert(const llvm::IntegerType* int_type) {
  // std::cout << fmt::format("{:#x}", int_type->getSignBit()) << std::endl;
  // std::cout << (int)(int_type->getSignBit() == 0x80000000) << std::endl;
  return IntegerType::Get(int_type->getBitWidth());
}

const ArrayType* Converter::Convert(const llvm::ArrayType* array_type) {
  return ArrayType::Get(Convert(array_type->getArrayElementType()),
                        array_type->getArrayNumElements());
}

const FunctionType* Converter::Convert(
    const llvm::FunctionType* function_type) {
  using namespace std;
  vector<const Type*> param_types;
  const auto ret_type = Convert(function_type->getReturnType());
  for (const auto param_type : function_type->params()) {
    param_types.emplace_back(Convert(param_type));
  }
  return FunctionType::Get(ret_type, param_types);
}

const StructType* Converter::Convert(const llvm::StructType* struct_type) {
  using namespace std;
  vector<const Type*> mem_types;
  for (const llvm::Type* type : struct_type->elements()) {
    mem_types.emplace_back(Convert(type));
  }
  return StructType::Get(mem_types);
}

Constant* Converter::Convert(
    const llvm::Constant* constant,
    const absl::flat_hash_map<const llvm::GlobalVariable*, GlobalVariable*>&
        global_map,
    const absl::flat_hash_map<const llvm::Function*, Function*>& function_map) {
  using namespace llvm;
  if (const auto data = dyn_cast<const ConstantData>(constant)) {
    return Convert(data, global_map, function_map);
  }
  if (const auto fn = dyn_cast<const llvm::Function>(constant)) {
    return function_map.at(fn);
  }
  if (const auto global = dyn_cast<const llvm::GlobalVariable>(constant)) {
    return global_map.at(global);
  }
  if (const auto aggregate = dyn_cast<ConstantAggregate>(constant)) {
    if (const auto const_struct = dyn_cast<ConstantStruct>(aggregate)) {
      return Convert(const_struct, global_map, function_map);
    }
  }
  // Pointer-to-pointer casts are no-ops for brick's opaque pointer type, e.g.
  // `bitcast ([5 x i32]* @g to i8*)` used as an llvm.memcpy argument.
  if (const auto const_expr = dyn_cast<ConstantExpr>(constant);
      const_expr && const_expr->isCast() &&
      const_expr->getType()->isPointerTy() &&
      const_expr->getOperand(0)->getType()->isPointerTy()) {
    return Convert(cast<llvm::Constant>(const_expr->getOperand(0)), global_map,
                   function_map);
  }
  errs() << *constant << "\n";
  assert(0);
}

Constant* Converter::Convert(
    const llvm::ConstantData* data,
    const absl::flat_hash_map<const llvm::GlobalVariable*, GlobalVariable*>&
        global_map,
    const absl::flat_hash_map<const llvm::Function*, Function*>& function_map) {
  using namespace llvm;
  if (const auto integer = dyn_cast<ConstantInt>(data)) {
    return Convert(integer);
  }
  if (const auto fp = dyn_cast<ConstantFP>(data)) {
    if (&fp->getValueAPF().getSemantics() == &APFloat::IEEEsingle()) {
      return ConvertFlt(fp);
    }
    if (&fp->getValueAPF().getSemantics() == &APFloat::IEEEdouble()) {
      return ConvertDbl(fp);
    }
    errs() << *fp << "\n";
    assert(0);
  }
  if (const auto sequential = dyn_cast<ConstantDataSequential>(data)) {
    return Convert(sequential, global_map, function_map);
  }
  if (const auto aggregate_zero = dyn_cast<ConstantAggregateZero>(data)) {
    return Convert(aggregate_zero);
  }
  if (const auto undef = dyn_cast<UndefValue>(data)) {
    // Related with <{ [8 x i8], [8 x i8] }> <{ [8 x i8] zeroinitializer, [8 x
    // i8] undef }>; Currently, the way for initializing is different, to be
    // decided later
    return Undef::Get(Convert(undef->getType()));
  }
  if (dyn_cast<ConstantPointerNull>(data)) {
    return NullPointer::Get();
  }

  errs() << *data << "\n";
  assert(0);
}

Constant* Converter::Convert(
    const llvm::ConstantDataSequential* sequential,
    const absl::flat_hash_map<const llvm::GlobalVariable*, GlobalVariable*>&
        global_map,
    const absl::flat_hash_map<const llvm::Function*, Function*>& function_map) {
  if (sequential->isCString())
    return String::Get(sequential->getAsCString().str());

  std::vector<Constant*> elements;

  for (auto i = 0; i < sequential->getNumElements(); i++) {
    elements.emplace_back(
        Convert(sequential->getElementAsConstant(i), global_map, function_map));
  }
  return Array::Get(elements);
}
Integer* Converter::Convert(const llvm::ConstantInt* integer) {
  const auto bw = integer->getBitWidth();

  return Integer::Get(IntegerType::Get(bw), *integer->getValue().getRawData());
}

Float* Converter::ConvertFlt(const llvm::ConstantFP* float_num) {
  return Float::Get(float_num->getValueAPF().convertToFloat());
}

Double* Converter::ConvertDbl(const llvm::ConstantFP* double_num) {
  return Double::Get(double_num->getValueAPF().convertToDouble());
}

Constant* Converter::Convert(const llvm::ConstantAggregateZero* zeros) {
  const auto llvm_type = zeros->getType();
  assert(llvm_type->isArrayTy());
  switch (const auto elem_type = Convert(llvm_type->getArrayElementType());
          elem_type->GetKind()) {
    case Type::Kind::kInteger:
      return Array::Get(
          {llvm_type->getArrayNumElements(),
           Integer::Get(dynamic_cast<const IntegerType*>(elem_type), 0)});
      break;
    case Type::Kind::kFloat:
      return Array::Get({llvm_type->getArrayNumElements(), Float::Get(0.0)});
      break;
    case Type::Kind::kDouble:
      return Array::Get({llvm_type->getArrayNumElements(), Double::Get(0.0)});
      break;
    default:
      break;
  }
  assert(0);
  return nullptr;
}

Struct* Converter::Convert(
    const llvm::ConstantStruct* const_struct,
    const absl::flat_hash_map<const llvm::GlobalVariable*, GlobalVariable*>&
        global_map,
    const absl::flat_hash_map<const llvm::Function*, Function*>& function_map) {
  using namespace std;

  vector<Constant*> members;
  for (auto i = 0; i < const_struct->getNumOperands(); ++i) {
    const auto llvm_member =
        dyn_cast<const llvm::Constant>(const_struct->getOperand(i));
    assert(llvm_member);
    members.emplace_back(Convert(llvm_member, global_map, function_map));
  }
  return Struct::Get(members);
}

}  // namespace brick
