; ModuleID = '/tmp/ikos-7mk0c_y2/test-requires.acsl_parsed.pp.bc'
source_filename = "test-requires.acsl_parsed.c"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

; Function Attrs: noinline nounwind uwtable
define dso_local i32 @f1(i32 noundef %0, i32 noundef %1) #0 !dbg !10 {
  call void @llvm.dbg.value(metadata i32 %0, metadata !15, metadata !DIExpression()), !dbg !16
  call void @llvm.dbg.value(metadata i32 %1, metadata !17, metadata !DIExpression()), !dbg !16
  %3 = icmp ne i32 %1, 0, !dbg !18
  %4 = zext i1 %3 to i32, !dbg !18
  call void @__ikos_assert(i32 noundef %4), !dbg !19
  %5 = icmp ne i32 %1, 0, !dbg !20
  br i1 %5, label %7, label %6, !dbg !22

6:                                                ; preds = %2
  unreachable, !dbg !23

7:                                                ; preds = %2
  %8 = sdiv i32 %0, %1, !dbg !25
  ret i32 %8, !dbg !26
}

declare void @__ikos_assert(i32 noundef) #1

; Function Attrs: noinline nounwind uwtable
define dso_local i32 @f2(i32 noundef %0, i32 noundef %1) #0 !dbg !27 {
  call void @llvm.dbg.value(metadata i32 %0, metadata !28, metadata !DIExpression()), !dbg !29
  call void @llvm.dbg.value(metadata i32 %1, metadata !30, metadata !DIExpression()), !dbg !29
  %3 = icmp ne i32 %1, 0, !dbg !31
  %4 = zext i1 %3 to i32, !dbg !31
  call void @__ikos_assert(i32 noundef %4), !dbg !32
  %5 = icmp ne i32 %1, 0, !dbg !33
  br i1 %5, label %7, label %6, !dbg !35

6:                                                ; preds = %2
  unreachable, !dbg !36

7:                                                ; preds = %2
  %8 = sdiv i32 %0, %1, !dbg !38
  ret i32 %8, !dbg !39
}

; Function Attrs: noinline nounwind uwtable
define dso_local i32 @main() #0 !dbg !40 {
  %1 = call i32 @__ikos_nondet_int(), !dbg !43
  call void @llvm.dbg.value(metadata i32 %1, metadata !44, metadata !DIExpression()), !dbg !45
  %2 = call i32 @__ikos_nondet_int(), !dbg !46
  call void @llvm.dbg.value(metadata i32 %2, metadata !47, metadata !DIExpression()), !dbg !45
  %3 = icmp sle i32 %2, 0, !dbg !48
  br i1 %3, label %4, label %7, !dbg !50

4:                                                ; preds = %0
  %5 = sub nsw i32 0, %2, !dbg !51
  %6 = add nsw i32 %5, 1, !dbg !52
  call void @llvm.dbg.value(metadata i32 %6, metadata !47, metadata !DIExpression()), !dbg !45
  br label %7, !dbg !53

7:                                                ; preds = %4, %0
  %.0 = phi i32 [ %6, %4 ], [ %2, %0 ], !dbg !45
  call void @llvm.dbg.value(metadata i32 %.0, metadata !47, metadata !DIExpression()), !dbg !45
  %8 = call i32 @f1(i32 noundef %1, i32 noundef %.0), !dbg !54
  %9 = sub nsw i32 %.0, 1, !dbg !55
  %10 = call i32 @f2(i32 noundef %1, i32 noundef %9), !dbg !56
  %11 = add nsw i32 %8, %10, !dbg !57
  ret i32 %11, !dbg !58
}

declare i32 @__ikos_nondet_int() #1

; Function Attrs: nocallback nofree nosync nounwind readnone speculatable willreturn
declare void @llvm.dbg.value(metadata, metadata, metadata) #2

attributes #0 = { noinline nounwind uwtable "frame-pointer"="all" "min-legal-vector-width"="0" "no-trapping-math"="true" "stack-protector-buffer-size"="8" "target-cpu"="x86-64" "target-features"="+cx8,+fxsr,+mmx,+sse,+sse2,+x87" "tune-cpu"="generic" }
attributes #1 = { "frame-pointer"="all" "no-trapping-math"="true" "stack-protector-buffer-size"="8" "target-cpu"="x86-64" "target-features"="+cx8,+fxsr,+mmx,+sse,+sse2,+x87" "tune-cpu"="generic" }
attributes #2 = { nocallback nofree nosync nounwind readnone speculatable willreturn }

!llvm.dbg.cu = !{!0}
!llvm.module.flags = !{!2, !3, !4, !5, !6, !7, !8}
!llvm.ident = !{!9}

!0 = distinct !DICompileUnit(language: DW_LANG_C99, file: !1, producer: "Ubuntu clang version 15.0.7", isOptimized: false, runtimeVersion: 0, emissionKind: FullDebug, splitDebugInlining: false, nameTableKind: None)
!1 = !DIFile(filename: "test-requires.acsl_parsed.c", directory: "/home/savteam/working/Test/temp_test/20260629", checksumkind: CSK_MD5, checksum: "ab9c2d2b00e19309a2529c83c80a39ce")
!2 = !{i32 7, !"Dwarf Version", i32 5}
!3 = !{i32 2, !"Debug Info Version", i32 3}
!4 = !{i32 1, !"wchar_size", i32 4}
!5 = !{i32 7, !"PIC Level", i32 2}
!6 = !{i32 7, !"PIE Level", i32 2}
!7 = !{i32 7, !"uwtable", i32 2}
!8 = !{i32 7, !"frame-pointer", i32 2}
!9 = !{!"Ubuntu clang version 15.0.7"}
!10 = distinct !DISubprogram(name: "f1", scope: !1, file: !1, line: 4, type: !11, scopeLine: 5, flags: DIFlagPrototyped, spFlags: DISPFlagDefinition, unit: !0, retainedNodes: !14)
!11 = !DISubroutineType(types: !12)
!12 = !{!13, !13, !13}
!13 = !DIBasicType(name: "int", size: 32, encoding: DW_ATE_signed)
!14 = !{}
!15 = !DILocalVariable(name: "a", arg: 1, scope: !10, file: !1, line: 4, type: !13)
!16 = !DILocation(line: 0, scope: !10)
!17 = !DILocalVariable(name: "b", arg: 2, scope: !10, file: !1, line: 4, type: !13)
!18 = !DILocation(line: 6, column: 21, scope: !10)
!19 = !DILocation(line: 6, column: 5, scope: !10)
!20 = !DILocation(line: 7, column: 5, scope: !21)
!21 = distinct !DILexicalBlock(scope: !10, file: !1, line: 7, column: 5)
!22 = !DILocation(line: 7, column: 5, scope: !10)
!23 = !DILocation(line: 7, column: 5, scope: !24)
!24 = distinct !DILexicalBlock(scope: !21, file: !1, line: 7, column: 5)
!25 = !DILocation(line: 8, column: 14, scope: !10)
!26 = !DILocation(line: 8, column: 5, scope: !10)
!27 = distinct !DISubprogram(name: "f2", scope: !1, file: !1, line: 12, type: !11, scopeLine: 13, flags: DIFlagPrototyped, spFlags: DISPFlagDefinition, unit: !0, retainedNodes: !14)
!28 = !DILocalVariable(name: "a", arg: 1, scope: !27, file: !1, line: 12, type: !13)
!29 = !DILocation(line: 0, scope: !27)
!30 = !DILocalVariable(name: "b", arg: 2, scope: !27, file: !1, line: 12, type: !13)
!31 = !DILocation(line: 14, column: 21, scope: !27)
!32 = !DILocation(line: 14, column: 5, scope: !27)
!33 = !DILocation(line: 15, column: 5, scope: !34)
!34 = distinct !DILexicalBlock(scope: !27, file: !1, line: 15, column: 5)
!35 = !DILocation(line: 15, column: 5, scope: !27)
!36 = !DILocation(line: 15, column: 5, scope: !37)
!37 = distinct !DILexicalBlock(scope: !34, file: !1, line: 15, column: 5)
!38 = !DILocation(line: 16, column: 14, scope: !27)
!39 = !DILocation(line: 16, column: 5, scope: !27)
!40 = distinct !DISubprogram(name: "main", scope: !1, file: !1, line: 18, type: !41, scopeLine: 19, spFlags: DISPFlagDefinition, unit: !0, retainedNodes: !14)
!41 = !DISubroutineType(types: !42)
!42 = !{!13}
!43 = !DILocation(line: 20, column: 13, scope: !40)
!44 = !DILocalVariable(name: "a", scope: !40, file: !1, line: 20, type: !13)
!45 = !DILocation(line: 0, scope: !40)
!46 = !DILocation(line: 21, column: 13, scope: !40)
!47 = !DILocalVariable(name: "b", scope: !40, file: !1, line: 21, type: !13)
!48 = !DILocation(line: 22, column: 10, scope: !49)
!49 = distinct !DILexicalBlock(scope: !40, file: !1, line: 22, column: 8)
!50 = !DILocation(line: 22, column: 8, scope: !40)
!51 = !DILocation(line: 22, column: 20, scope: !49)
!52 = !DILocation(line: 22, column: 24, scope: !49)
!53 = !DILocation(line: 22, column: 16, scope: !49)
!54 = !DILocation(line: 23, column: 12, scope: !40)
!55 = !DILocation(line: 23, column: 29, scope: !40)
!56 = !DILocation(line: 23, column: 23, scope: !40)
!57 = !DILocation(line: 23, column: 21, scope: !40)
!58 = !DILocation(line: 23, column: 5, scope: !40)