#include <stdio.h>
#include <stdlib.h>
#include"__RVC_Stack_Monitor.h"
#define MAX_SIZE 100

/*// 定义栈结构
typedef struct {
    int items[MAX_SIZE];
    int top;
} Stack;

// 初始化栈
void initializeStack(Stack *stack) {
    stack->top = -1;
}

// 检查栈是否为空
int isEmpty(Stack *stack) {
    return stack->top == -1;
}

// 检查栈是否已满
int isFull(Stack *stack) {
    return stack->top == MAX_SIZE - 1;
}

// 入栈操作
void push(Stack *stack, int value) {
    if (isFull(stack)) {
        printf("Stack Overflow\n");
        return;
    }
    stack->items[++stack->top] = value;
}

// 出栈操作
int pop(Stack *stack) {
    if (isEmpty(stack)) {
        printf("Stack Underflow\n");
        return -1;
    }
    return stack->items[stack->top--];
}

// 查看栈顶元素
int peek(Stack *stack) {
    if (isEmpty(stack)) {
        printf("Stack is empty\n");
        return -1;
    }
    return stack->items[stack->top];
}*/

int main() {
/*    Stack stack;
    initializeStack(&stack);*/

   /* __RVC_Stack_push();
    __RVC_Stack_push();
    __RVC_Stack_pop();*/

   /* __RVC_Stack_push();
    __RVC_Stack_push();
    __RVC_Stack_push();
    __RVC_Stack_pop();
    __RVC_Stack_pop();*/

   /* __RVC_Stack_push();*/


/*    //((())))
    __RVC_Stack_push();
    __RVC_Stack_push();
    __RVC_Stack_push();
    __RVC_Stack_pop();
    __RVC_Stack_pop();
    __RVC_Stack_pop();
    __RVC_Stack_pop();*/

    //()()())
  /*  __RVC_Stack_push();
    __RVC_Stack_pop();
    __RVC_Stack_push();
    __RVC_Stack_pop();
    __RVC_Stack_push();
    __RVC_Stack_pop();
    __RVC_Stack_pop();*/
    __RVC_Stack_push();
    __RVC_Stack_push();
    __RVC_Stack_pop();
    __RVC_Stack_pop();
    __RVC_Stack_pop();
      RVC_dump();
  //  __RVC_Stack_pop();


   /* __RVC_Stack_pop();
    __RVC_Stack_pop();
    __RVC_Stack_pop();*/

   /* //((())
    __RVC_Stack_push();
    __RVC_Stack_push();
    __RVC_Stack_push();
    __RVC_Stack_pop();
    __RVC_Stack_pop();*/



  /*  __RVC_Stack_pop();*/










  /*  printf("Top element: %d\n", peek(&stack));

    printf("Popped element: %d\n", pop(&stack));
    printf("Popped element: %d\n", pop(&stack));

    printf("Top element: %d\n", peek(&stack));*/

    return 0;
}