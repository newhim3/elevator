#pragma once
#include "Common.h"

class PassengerList{//装乘客的有序链表 和  初始从按序号来排文件转为按时间排序的乘客链表
public:
    struct Node{
        Passenger data;
        Node *next = nullptr;
    };
private:
    Node *head;
    int len=0;
public:
    PassengerList(){
        head = new Node();//建个头结点
    }
    ~PassengerList(){//从头删到尾
        while (head != nullptr) {
            Node* tmp = head;
            head = head->next;
            delete tmp;
        }
    }

//等着到点入场的乘客
    //把带时间排序的有序链表弹出给队列
    bool popFront(Passenger &out){  
        if(head->next==nullptr){return false;}
        Node *tmp=head->next;
        out=tmp->data;//保存弹出数据,用于插入队列
        head->next=tmp->next;
        delete tmp;
        len--;
        return true;
    }




//给候梯的队列的函数
    // 按到达时间升序插入待到达乘客链表
    void insertByTime(const Passenger &val){
        Node *p=head;
        while(p->next!=nullptr && p->next->data.arriveTime<=val.arriveTime){
            p=p->next;
        }
        Node *node =new Node();
        node->data=val;
        node->next=p->next;
        p->next=node;
        len++;
    }


//给电梯中的乘客队列

    // 按目标楼层从小到大有序插入（给电梯上客用）
    void insertByFloor(const Passenger &val) {
        Node *p=head;
        while ((p->next!=nullptr) && (p->next->data.targetFloor <= val.targetFloor)){
            p=p->next;
        }
        Node *node=new Node();
        node->data=val;
        node->next=p->next;
        p->next=node;
        len++;
    }
    //电梯判断掉头的问题
    // 判断梯内有没有乘客要去比 floor 更高的楼层
    bool hasFloorAbove(int floor)const{
        for (Node *p=head->next; p != nullptr; p=p->next) {
            if (p->data.targetFloor>floor) {
                return true;
            }
        }
        return false;
    }

    // 判断梯内有没有乘客要去比 floor 更低的楼层（下行判调头）
    bool hasFloorBelow(int floor) const{
        for (Node *p = head->next; p != nullptr; p = p->next) {
            if (p->data.targetFloor < floor) {
                return true;
            }
        }
        return false;
    }

    //让乘客按楼层下电梯
    int removeByFloor(int floor){
        Node* p=head;
        int count=0;
        while(p->next!=nullptr){
            if (p->next->data.targetFloor == floor) {
                Node* tmp=p->next;
                p->next=tmp->next;
                delete tmp;
                len--;
                count++;
            }
            else{
                p = p->next;
            }
        }
        return count;
    }


//主要是datamanger要用的
    // 按编号查找乘客（找到返回指针可直接修改，找不到返回 nullptr）
    Passenger* findById(int id) {
        for (Node* p = head->next; p != nullptr; p = p->next) {
            if (p->data.id == id) {
                return &(p->data);
            }
        }
        return nullptr;
    }

    // 按编号删除乘客
    bool removeById(int id) {
        Node* p=head;
        while (p->next!=nullptr) {
            if (p->next->data.id==id) {
                Node* tmp=p->next;
                p->next=tmp->next;
                delete tmp;
                len--;
                return true;
            }
            p=p->next;
        }
        return false;
    }

    // 清空所有乘客节点（重新生成或导入乘客数据前）
    void clear(){
        while (head->next != nullptr) {
            Node* tmp = head->next;
            head->next = tmp->next;
            delete tmp;
        }
        len = 0;
    }
//可视化和数据管理要用，方便这个保存、打印、导出和显示乘客信息。
    // 返回第一个真正的乘客节点指针（只读），供外部用普通 for 循环遍历
    const Node* getFirst() const{return head->next;}
    
    bool empty() const{return len == 0;}
    int size() const{return len;}
    const Passenger& front() const{return head->next->data;}
};



//链表队列
class FloorQueue{
private:
    struct Node{
        Passenger data;
        Node *next = nullptr;
    };
    Node *head;
    Node *rear;
    int len=0;
public:
    FloorQueue(){
        head=new Node();//建个头结点
        rear=head;
    }
    ~FloorQueue() {//从头删到尾
        while(head != nullptr){
            Node* tmp=head;
            head=head->next;
            delete tmp;
        }
    }
    void push(const Passenger &p){
        Node *node=new Node();
        node->data=p;
        node->next=nullptr;
        rear->next=node;
        rear=rear->next;
        len++;
    }
    bool pop(Passenger &out){
        if(len==0){return false;}
        Node *tmp=head->next;
        out=tmp->data;
        head->next = tmp->next;
        if(rear==tmp){rear=head;}// 删除最后一个乘客特殊情况
        delete tmp;
        len--;
        return true;
    }
    
    bool empty() const{return len==0;}
    int size() const{return len;}
    const Passenger &getFront(){
        return head->next->data;
    }
    // 监控端按出队次序读取，不能修改节点或移动队头。
    template<class Visitor>
    void visit(Visitor read) const {
        for (const Node* n = head->next; n; n = n->next) read(n->data);
    }
};

/*  使用循环队列进行练习
class FloorQueue{
private:
    Passenger data[200];
    int front=0;
    int rear=0;
    int len=0;
public:
    void push(const Passenger &p){
        data[rear]=p;
        rear=(rear+1)%200;
        len++;
    }
    bool pop(Passenger &out){
        if(len == 0) return false;
        out=data[front];
        front=(front+1)%200;
        len--;
        return true;
    }
    const Passenger &getFront() const{
        return data[front];
    }
    bool empty() const{return len==0;}
    int size() const{return len;}
};
*/
