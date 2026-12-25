def rewrite_tc : Flag<["-"], "rewrite-tc">, Flags<[CC1Option]>, Group<Action_Group>,
  HelpText<"Rewrite TC source to C">;
def rewrite_tc_line : Flag<["-"], "line">, Flags<[CC1Option]>,
  HelpText<"Insert line info when rewrite TC">;
def cstar_verify : Flag<["-"], "cstar-verify">, Flags<[NoXarchOption]>,
  Group<Action_Group>,
  HelpText<"Verify TC source with C*: rewrite to C, then run `cstarc tc`">;
def nullability_check : Joined<["-"], "nullability-check=">, Flags<[CC1Option]>,
  HelpText<"Select Nullability Check Enable Zone">,
  Values<"safeonly,all">, NormalizedValuesScope<"LangOptions">,
  NormalizedValues<["NC_SAFE", "NC_ALL"]>,
  MarshallingInfoEnum<LangOpts<"NullabilityCheck">, "NC_SAFE">;
def fverify_acsl : Flag<["-"], "fverify-acsl">, Flags<[CC1Option]>,
    HelpText<"Lower ACSL contract comments to verification intrinsics">,
    MarshallingInfoFlag<LangOpts<"VerifyACSL">>;
def E_Group : OptionGroup<"<E group>">, Group<Diag_Group>, DocFlatten;
def E_value_Group : OptionGroup<"<E (with value) group>">, Group<E_Group>,
                    DocFlatten;
def E_Joined : Joined<["-"], "E">, Group<E_Group>, Flags<[CC1Option, CoreOption]>,
  MetaVarName<"<error>">, HelpText<"Enable the specified error">;