/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   为子节点添加孙子节点
 * @file    demo_tree.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-07
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include <iostream>
#include <string>

#include "yy/YLibraryGuard.h"
#include "yy/YTree.h"

int main()
{
    yy::LibraryGuard guard;  // 库生命周期：构造初始化 / 析构按序释放
    std::cout << "=== Tree Data Structure Demo ===\n" << std::endl;

    // 创建根节点
    auto root = YTreeNode<int, std::string>::getTreeNode( 1, "Root" );

    // 添加子节点
    auto child1 = root->addChild( 2, "Child1" );
    auto child2 = root->addChild( 3, "Child2" );

    // 为子节点添加孙子节点
    child1->addChild( 4, "Grandchild1_1" );
    child1->addChild( 5, "Grandchild1_2" );
    child2->addChild( 6, "Grandchild2_1" );

    // 遍历树
    std::cout << "[Test 1] Tree traversal:" << std::endl;
    for ( auto node : *root )
    {
        std::cout << "  Node: key=" << node->getKey()
                  << ", value=" << node->getValue() << std::endl;
    }
    std::cout << std::endl;

    // 查找节点
    std::cout << "[Test 2] Find node:" << std::endl;
    auto found = YTreeNode<int, std::string>::findNode( root, 5 );
    if ( found )
    {
        std::cout << "  Found node: key=" << found->getKey()
                  << ", value=" << found->getValue() << std::endl;
    }
    else
    {
        std::cout << "  Node not found" << std::endl;
    }
    std::cout << std::endl;

    // 获取子节点
    std::cout << "[Test 3] Get children of root:" << std::endl;
    auto children = root->getChildren();
    for ( auto child : children )
    {
        std::cout << "  Child: key=" << child->getKey()
                  << ", value=" << child->getValue()
                  << ", has children=" << child->haveChildren() << std::endl;
    }
    std::cout << std::endl;

    // 修改节点值
    std::cout << "[Test 4] Modify node value:" << std::endl;
    child1->SetValue( "ModifiedChild1" );
    std::cout << "  Modified child1 value: " << child1->getValue() << std::endl;
    std::cout << std::endl;

    // 删除节点
    std::cout << "[Test 5] Remove node:" << std::endl;
    bool removed = YTreeNode<int, std::string>::removeNode( root, 4 );
    std::cout << "  Remove node 4: " << ( removed ? "success" : "failed" )
              << std::endl;
    std::cout << "  Child1 has children: " << child1->haveChildren()
              << std::endl;
    std::cout << std::endl;

    std::cout << "=== Tree demo completed! ===" << std::endl;
    return 0;
}
