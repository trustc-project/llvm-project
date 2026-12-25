def TCTraitMissing : DiagGroup<"tc-trait-missing">;
def TCOwnedStruct : DiagGroup<"tc-owned-struct">;
def AcslContract : DiagGroup<"acsl-contract">;

def DerefNullable : DiagGroup<"deref-nullable">;
def PassNullable : DiagGroup<"pass-nullable">;
def ReturnNullable : DiagGroup<"return-nullable">;
def CastNullable : DiagGroup<"cast-nullable">;
def AssignNullable : DiagGroup<"assign-nullable">;
def AssignNonnull : DiagGroup<"assign-nonnull">;
def InitNonnull : DiagGroup<"init-nonnull">;
def TCNullability : DiagGroup<"tc-nullability",
                                   [DerefNullable,
                                    PassNullable,
                                    ReturnNullable,
                                    CastNullable,
                                    AssignNullable,
                                    AssignNonnull,
                                    InitNonnull]>;

def UseMovedOwned : DiagGroup<"use-moved-owned">;
def UseUninitOwned : DiagGroup<"use-uninit-owned">;
def UseOwned : DiagGroup<"use-owned",[UseMovedOwned, UseUninitOwned]>;
def AssignMovedOwned : DiagGroup<"assign-moved-owned">;
def AssignUninitOwned : DiagGroup<"assign-uninit-owned">;
def AssignOwned :  DiagGroup<"assign-owned",[AssignUninitOwned, AssignMovedOwned]>;
def CastMovedOwned : DiagGroup<"cast-moved-owned">;
def CastOwned : DiagGroup<"cast-owned", [CastMovedOwned]>;
def CheckMemoryLeak : DiagGroup<"check-memory-leak">;
def DestructOwnedStruct : DiagGroup<"destruct-owned-struct">;
def PartiallyMovedStruct : DiagGroup<"partially-moved-struct">;
def OwnedQualifierType : DiagGroup<"owned-qualifier-type">;
def TCOwnership : DiagGroup<"tc-ownership",
                                [UseOwned,
                                 AssignOwned,
                                 CastOwned,
                                 CheckMemoryLeak,
                                 PartiallyMovedStruct,
                                 DestructOwnedStruct,
                                 OwnedQualifierType]>;

def AssignBorrowed : DiagGroup<"assign-borrowed">;
def MoveBorrowed : DiagGroup<"move-borrowed">;
def UseMutablyBorrowed : DiagGroup<"use-mutably-borrowed">;
def RepeatedBorrow : DiagGroup<"repeated-borrow">;
def ReturnLocalBorrow : DiagGroup<"return-local-borrow">;
def ShortLifeBorrow : DiagGroup<"short-life-borrow">;
def TCBorrow : DiagGroup<"tc-borrow",
                                [AssignBorrowed,
                                 MoveBorrowed,
                                 UseMutablyBorrowed,
                                 RepeatedBorrow,
                                 ReturnLocalBorrow,
                                 ShortLifeBorrow]>;

def TCSafetyCheck : DiagGroup<"tc-safety-check",
                                [TCNullability,
                                 TCOwnership,
                                 TCBorrow]>;