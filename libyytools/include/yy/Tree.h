/*******************************************************************************
 * @copyright
 * *****************************************************************************
 * @brief
 * @file    Tree.h
 * @author
 * @version 0.0.1
 * @date    2025-03-05
 * *****************************************************************************
 * @remarks
 ******************************************************************************/

#ifndef TREE_H
#define TREE_H

#include <algorithm>
#include <memory>
#include <vector>

template <typename Key, typename Value>
class TreeNode
{
public:
    using TreeType = TreeNode<Key, Value>;
    using Ptr      = std::shared_ptr<TreeType>;

    class Iterator
    {
    public:
        explicit Iterator( Ptr root )
            : current( root )
        {
            if ( current )
            {
                stack.push_back( current );
            }
        }

        Iterator()
            : current( nullptr )
        {
        }

        // 解引用操作符
        Ptr operator*() const { return current; }

        // 前置递增操作符
        Iterator& operator++()
        {
            if ( !stack.empty() )
            {
                Ptr top = stack.back();
                stack.pop_back();
                for ( auto it = top->children_.rbegin();
                      it != top->children_.rend();
                      ++it )
                {
                    stack.push_back( *it );
                }
                if ( !stack.empty() )
                {
                    current = stack.back();
                }
                else
                {
                    current = nullptr;
                }
            }
            else
            {
                current = nullptr;
            }
            return *this;
        }

        // 后置递增操作符
        Iterator operator++( int )
        {
            Iterator temp = *this;
            ++( *this );
            return temp;
        }

        // 相等比较操作符
        bool operator==( const Iterator& other ) const
        {
            return current == other.current;
        }

        // 不等比较操作符
        bool operator!=( const Iterator& other ) const
        {
            return !( *this == other );
        }

    private:
        Ptr current;
        std::vector<Ptr> stack;
    };

    TreeNode( const Key& key, const Value& value )
        : key_( key )
        , value_( value )
    {
    }

    // 预分配子节点数量
    void Reserve( int size ) { children_.reserve( size ); }

    // 添加子节点
    void AddChild( Ptr child ) { children_.emplace_back( child ); }

    Ptr AddChild( const Key& key, const Value& value )
    {
        Ptr p = std::make_shared<TreeType>( key, value );
        children_.emplace_back( p );
        return p;
    }

    // 删除子节点
    void RemoveChild( const Key& key )
    {
        children_.erase( std::remove_if( children_.begin(),
                                         children_.end(),
                                         [ &key ]( const Ptr& child )
                                         { return child->key_ == key; } ),
                         children_.end() );
    }

    // 清除所有子节点
    void Clear() { children_.clear(); }

    // 获取key
    const Key& GetKey() const { return key_; }

    // 获取value
    const Value& GetValue() const { return value_; }

    // 获取子节点
    std::vector<Ptr> GetChildren() { return children_; };

    // 是否有子节点
    bool HaveChildren() { return !children_.empty(); }

    // 设置value
    void SetValue( const Value& value ) { value_ = value; }

    //=========================================================================
    static Ptr GetTreeNode( const Key& key, const Value& value )
    {
        return std::make_shared<TreeType>( key, value );
    }

    // 全局搜索
    static Ptr FindNode( const Ptr root, const Key& key )
    {
        if ( root->key_ == key )
        {
            return root;
        }

        for ( const auto& child : root->children_ )
        {
            Ptr result = FindNode( child, key );
            if ( result )
            {
                return result;
            }
        }
        return nullptr;
    }

    // 全局删除
    static bool RemoveNode( Ptr& root, const Key& key )
    {
        if ( !root )
        {
            return false;
        }

        if ( root->key_ == key )
        {
            root.reset();
            return true;
        }

        auto it = std::remove_if( root->children_.begin(),
                                  root->children_.end(),
                                  [ &key ]( const Ptr& node )
                                  { return node->key_ == key; } );

        if ( it != root->children_.end() )
        {
            root->children_.erase( it );
            return true;
        }

        for ( auto& child : root->children_ )
        {
            if ( RemoveNode( child, key ) )
            {
                return true;
            }
        }

        return false;
    }

    // 迭代器开始
    Iterator begin() { return Iterator( std::make_shared<TreeType>( *this ) ); }

    // 迭代器结束
    Iterator end() { return Iterator(); }

private:
    Key key_;
    Value value_;
    std::vector<Ptr> children_;
};

#if 0  // test
#include <iostream>
// 示例用法
int test()
{
    auto root        = TreeNode<std::string, int>::GetTreeNode( "root", 0 );
    auto child1      = root->AddChild( "child1", 1 );
    auto child2      = root->AddChild( "child2", 2 );
    auto grandChild1 = child1->AddChild( "grandChild1", 3 );

    for ( auto noot : *root )
    {
        std::cout << noot->GetKey() << "  " << noot->GetValue() << "\n";
    }

    // 查找节点
    auto foundNode =
        TreeNode<std::string, int>::FindNode( root, "grandChild1" );
    if ( foundNode )
    {
        std::cout << "Found: " << foundNode->GetKey()
                  << ", Value: " << foundNode->GetValue() << std::endl;
    }
    else
    {
        std::cout << "Not Found" << std::endl;
    }

    // 删除节点
    bool isRemoved = TreeNode<std::string, int>::RemoveNode( root, "child1" );
    if ( isRemoved )
    {
        std::cout << "Node removed successfully." << std::endl;
    }
    else
    {
        std::cout << "Node not found or failed to remove." << std::endl;
    }

    return 0;
}

#endif

#endif  // TREE_H
