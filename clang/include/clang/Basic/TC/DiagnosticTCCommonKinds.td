// Minimal ACSL contract support (-fverify-acsl).
def err_acsl_side_effect : Error<"an ACSL annotation must not have side effects">;
def warn_acsl_contract_not_checked : Warning<"the ACSL contract of '%0' is not checked here: %1">,
  InGroup<AcslContract>;
def warn_acsl_contract_on_definition : Warning<
  "contract on this definition is not checked at call sites before it; "
  "declare it on a prototype">, InGroup<AcslContract>;
def err_unsafe_action : Error<"%0 is forbidden in the safe zone">;
def err_safe_zone_decl : Error<"%select{|'_Safe'|'_Unsafe'}0 can only appear before on function or statement or parenthesized expression"> ;
def err_union_member_access_in_safe_zone : Error<"access to union field is _Unsafe and requires _Unsafe block">;