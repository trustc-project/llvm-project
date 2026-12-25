#include <stdio.h>
#include <stdlib.h>
#include <stack>
//#include"__RVC_Stackp_Monitor.h"
#include <iostream>
#include <stack>

int main() {
    // 创建一个栈
    std::stack<int> myStack;
    std::stack<int> myStack2;
    std::cout<<&myStack<<std::endl<<&myStack2<<std::endl;



    // 压入元素到栈中
    myStack.push(10);
    myStack.push(20);
    myStack.push(30);

    // 弹出栈顶元素
    std::cout << "Top element of stack: " << myStack.top() << std::endl;

    // 弹出栈顶元素
    myStack.pop();

    // 输出栈中的元素数量
    std::cout << "Size of stack: " << myStack.size() << std::endl;

    // 检查栈是否为空
    if (myStack.empty()) {
        std::cout << "Stack is empty." << std::endl;
    } else {
        std::cout << "Stack is not empty." << std::endl;
    }

    return 0;
}