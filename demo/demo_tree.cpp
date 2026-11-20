#include <iostream>
#include <string>

#include "yy/tree.h"

int main()
{
    std::cout << "=== Tree Data Structure Demo ===\n" << std::endl;

    // 创建根节点
    auto root = TreeNode<int, std::string>::GetTreeNode( 1, "Root" );

    // 添加子节点
    auto child1 = root->AddChild( 2, "Child1" );
    auto child2 = root->AddChild( 3, "Child2" );

    // 为子节点添加孙子节点
    child1->AddChild( 4, "Grandchild1_1" );
    child1->AddChild( 5, "Grandchild1_2" );
    child2->AddChild( 6, "Grandchild2_1" );

    // 遍历树
    std::cout << "[Test 1] Tree traversal:" << std::endl;
    for ( auto node : *root )
    {
        std::cout << "  Node: key=" << node->GetKey()
                  << ", value=" << node->GetValue() << std::endl;
    }
    std::cout << std::endl;

    // 查找节点
    std::cout << "[Test 2] Find node:" << std::endl;
    auto found = TreeNode<int, std::string>::FindNode( root, 5 );
    if ( found )
    {
        std::cout << "  Found node: key=" << found->GetKey()
                  << ", value=" << found->GetValue() << std::endl;
    }
    else
    {
        std::cout << "  Node not found" << std::endl;
    }
    std::cout << std::endl;

    // 获取子节点
    std::cout << "[Test 3] Get children of root:" << std::endl;
    auto children = root->GetChildren();
    for ( auto child : children )
    {
        std::cout << "  Child: key=" << child->GetKey()
                  << ", value=" << child->GetValue()
                  << ", has children=" << child->HaveChildren() << std::endl;
    }
    std::cout << std::endl;

    // 修改节点值
    std::cout << "[Test 4] Modify node value:" << std::endl;
    child1->SetValue( "ModifiedChild1" );
    std::cout << "  Modified child1 value: " << child1->GetValue() << std::endl;
    std::cout << std::endl;

    // 删除节点
    std::cout << "[Test 5] Remove node:" << std::endl;
    bool removed = TreeNode<int, std::string>::RemoveNode( root, 4 );
    std::cout << "  Remove node 4: " << ( removed ? "success" : "failed" )
              << std::endl;
    std::cout << "  Child1 has children: " << child1->HaveChildren()
              << std::endl;
    std::cout << std::endl;

    std::cout << "=== Tree demo completed! ===" << std::endl;
    return 0;
}
