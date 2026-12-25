/
// Created by sd on 2021/11/28.
//

#ifndef LEARN_C_TEST_H
#define LEARN_C_TEST_H

class Base {
public:
    virtual void setXY(int,int)=0;
};
class Point:Base{
public:
    Point(){}
    Point(int x, int y){
        this->setXY(x,y);
    }
    int x;
    int y;
    virtual void setXY(int x,int y){
        this->setX(x);
        this->setY(y);
    };
    void setX(int x){this->x=x;}
    void setY(int y){this->y=y;}
};
class Line{
public:
    Line(Point& p1,Point& p2){
        this->setP1(p1);
        this->setP2(p2);
    }
    Point p1;
    Point p2;
    void setP1(Point& p){
        this->p1=p;
    }
    void setP2(Point& p){
        this->p2=p;
    }
};

#endif //LEARN_C_TEST_H