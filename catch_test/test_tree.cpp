/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   源码文件：test_tree.cpp
 * @file    test_tree.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-11
 * **********************************************************************
 * @remarks
 * 覆盖：建树 / 先序遍历 / 查找 / 删除子节点 / 删除任意节点 /
 *       根节点删除 / 值修改。
 ************************************************************************/

#include <string>
#include <vector>

#include "yy/YTree.h"

#include "catch.hpp"

using StringTree = YTreeNode<std::string, int>;

TEST_CASE( "tree build and preorder iteration" )
{
    auto root = StringTree::getTreeNode( "root", 0 );
    REQUIRE( root != nullptr );
    CHECK( root->getKey() == "root" );
    CHECK( root->getValue() == 0 );
    CHECK_FALSE( root->haveChildren() );

    auto child1 = root->addChild( "child1", 1 );
    auto child2 = root->addChild( "child2", 2 );
    auto grand1 = child1->addChild( "grand1", 3 );
    REQUIRE( grand1 != nullptr );

    CHECK( root->haveChildren() );
    CHECK( root->getChildren().size() == 2 );
    CHECK( child1->haveChildren() );
    CHECK_FALSE( child2->haveChildren() );

    std::vector<std::string> keys;
    for ( auto node : *root )
    {
        keys.push_back( node->getKey() );
    }

    // 先序：root → child1 → grand1 → child2
    REQUIRE( keys.size() == 4 );
    CHECK( keys[ 0 ] == "root" );
    CHECK( keys[ 1 ] == "child1" );
    CHECK( keys[ 2 ] == "grand1" );
    CHECK( keys[ 3 ] == "child2" );
}

TEST_CASE( "tree find and remove" )
{
    auto root = StringTree::getTreeNode( "root", 0 );
    auto c1   = root->addChild( "c1", 1 );
    auto c2   = root->addChild( "c2", 2 );
    c1->addChild( "g1", 11 );
    c2->addChild( "g2", 22 );

    auto found = StringTree::findNode( root, "g2" );
    REQUIRE( found != nullptr );
    CHECK( found->getValue() == 22 );

    CHECK( StringTree::findNode( root, "missing" ) == nullptr );

    // 删除直接子节点
    root->removeChild( "c1" );
    CHECK( root->getChildren().size() == 1 );
    CHECK( StringTree::findNode( root, "c1" ) == nullptr );
    CHECK( StringTree::findNode( root, "g1" ) == nullptr );

    // 递归删除深层节点
    CHECK( StringTree::removeNode( root, "g2" ) );
    CHECK( StringTree::findNode( root, "g2" ) == nullptr );
    CHECK_FALSE( StringTree::removeNode( root, "g2" ) );

    // 删除根节点：root 被置空
    CHECK( StringTree::removeNode( root, "root" ) );
    CHECK( root == nullptr );
    CHECK_FALSE( StringTree::removeNode( root, "root" ) );
}

TEST_CASE( "tree value and clear" )
{
    auto root = StringTree::getTreeNode( "root", 1 );
    root->addChild( "a", 2 );
    root->addChild( "b", 3 );

    root->SetValue( 42 );
    CHECK( root->getValue() == 42 );

    root->clear();
    CHECK_FALSE( root->haveChildren() );
    CHECK( root->getChildren().empty() );
}
