// Minimal ACSL contract support (-fverify-acsl).
def err_acsl_unsupported_clause : Error<
  "unsupported ACSL clause '%0' (supported: assert, admit, check, requires, ensures)">;
def err_acsl_unsupported_construct : Error<"unsupported ACSL construct '%0'">;
def err_acsl_expected_keyword : Error<"expected an ACSL clause keyword">;
def err_acsl_expected_semicolon : Error<"expected ';' after ACSL clause">;
def err_acsl_empty_clause : Error<"empty ACSL clause">;
def err_acsl_clause_context : Error<"%0">;
def warn_acsl_ignored : Warning<"ignoring ACSL annotation: %0">,
  InGroup<AcslContract>;
def err_acsl_old_requires_paren : Error<"expected '(' after '\\old'">;
def err_acsl_result_in_requires : Error<"'\\result' is only allowed in an 'ensures' clause">;
def err_acsl_contract_not_function : Error<"ACSL function contract must precede a function declaration">;
def err_acsl_old_guard_not_stable : Error<"'\\old' memory guard depends on the exit state">;
def err_acsl_old_in_non_ensures : Error<"'\\old' is only allowed in an 'ensures' clause">;
def err_acsl_result_in_non_ensures : Error<"'\\result' is only allowed in an 'ensures' clause">;
def err_acsl_result_in_old : Error<"'\\result' cannot appear inside '\\old'">;

// TC trait warnings and errors.
def invalid_param_for_trait_member : Error<"the first parameter of _Trait member function must be 'This* this'">;
def err_unexpected_token_for_impl_trait_decl : Error<"unexpected token for ImplTraitDecl">;
def err_expected_identifier_after_trait : Error<"expected identifier after _Trait">;
def err_trait_def_not_at_top_level : Error<"_Trait is only allowed to be defined at top-level">;
def err_invalid_trait : Error<"invalid syntax, semi not expected after '_Trait %0'">;
def err_multi_trait_call_func : Error<"%0 cannot directly call functions">;
def err_impl_trait_for_borrow_type : Error<"cannot implement _Trait for '_Borrow' qualified type">;

// TC _Owned struct
def err_tag_name : Error<"must ignore '_Owned struct' tag before struct name">;
def err_inconsistent_tag_name : Error<"inconsistent tag before struct name">;

// TC generic warnings and errors.
def err_extended_type_not_generic_typealias : Error<"extended type of a TC member function cannot be a generic typealias">;
def err_generic_typealias_not_within_function : Error<"TC generic typealias cannot be declared within a function">;
def err_tc_unsupported_generic_function_specialization : Error<
  "TC does not support explicit specialization of generic function %0">;

// TC ownership warnings and errors.
def err_borrow_not_init : Error<"variable declarations of _Borrow qualified must be initialized">;
def err_borrow_member_function_type : Error<
  "extended type of a TC member function cannot be a '_Borrow' qualified type">;

// TC operator overload errors.
def err_unsupport_overload_type : Error<"unsupported operator type">;
