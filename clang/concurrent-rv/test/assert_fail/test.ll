; ModuleID = 'test.c'
source_filename = "test.c"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-f80:128-n8:16:32:64-S128"
target triple = "x86_64-unknown-linux-gnu"

@.str = private unnamed_addr constant [13 x i8] c"test.c:10:21\00", align 1
@.str.1 = private unnamed_addr constant [8 x i8] c"p = %p\0A\00", align 1
@.str.2 = private unnamed_addr constant [12 x i8] c"test.c:12:5\00", align 1

; Function Attrs: noinline nounwind optnone uwtable
define dso_local ptr @fake_alloc(i32 noundef %n) #0 {
entry:
  %n.addr = alloca i32, align 4
  store i32 %n, ptr %n.addr, align 4
  ret ptr null
}

; Function Attrs: noinline nounwind optnone uwtable
define dso_local i32 @main() #0 {
entry:
  %retval = alloca i32, align 4
  %p = alloca ptr, align 8
  %key_2 = alloca ptr, align 8
  %RVC_rt_1 = alloca i32, align 4
  store i32 0, ptr %retval, align 4
  %call = call ptr @fake_alloc(i32 noundef 10)
  store ptr %call, ptr %p, align 8
  %0 = load ptr, ptr %p, align 8
  store ptr %0, ptr %key_2, align 8
  %1 = load ptr, ptr %key_2, align 8
  call void @__RVC_FailCheck_allocResult(ptr noundef %1, ptr noundef @.str)
  %2 = load ptr, ptr %p, align 8
  %call1 = call i32 (ptr, ...) @printf(ptr noundef @.str.1, ptr noundef %2)
  store i32 0, ptr %RVC_rt_1, align 4
  call void @__RVC_FailCheck_endProg(ptr noundef @.str.2)
  ret i32 0
}

declare void @__RVC_FailCheck_allocResult(ptr noundef, ptr noundef) #1

declare i32 @printf(ptr noundef, ...) #1

declare void @__RVC_FailCheck_endProg(ptr noundef) #1

attributes #0 = { noinline nounwind optnone uwtable "frame-pointer"="all" "min-legal-vector-width"="0" "no-trapping-math"="true" "stack-protector-buffer-size"="8" "target-cpu"="x86-64" "target-features"="+cx8,+fxsr,+mmx,+sse,+sse2,+x87" "tune-cpu"="generic" }
attributes #1 = { "frame-pointer"="all" "no-trapping-math"="true" "stack-protector-buffer-size"="8" "target-cpu"="x86-64" "target-features"="+cx8,+fxsr,+mmx,+sse,+sse2,+x87" "tune-cpu"="generic" }

!llvm.module.flags = !{!0, !1, !2, !3, !4}
!llvm.ident = !{!5}

!0 = !{i32 1, !"wchar_size", i32 4}
!1 = !{i32 7, !"PIC Level", i32 2}
!2 = !{i32 7, !"PIE Level", i32 2}
!3 = !{i32 7, !"uwtable", i32 2}
!4 = !{i32 7, !"frame-pointer", i32 2}
!5 = !{!"clang version 15.0.4 (https://gitee.com/trustc/llvm-project.git 4cbea92a81fac2c2d00cbf8ce8e7d6d247035b4f)"}
