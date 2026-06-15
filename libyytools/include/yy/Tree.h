/*******************************************************************************
 * @copyright
 * Copyright (c) 2024  All rights reserved.
 * *****************************************************************************
 * @brief   Tree data structure (header-only, Qt-free version using STL)
 * @file    Tree.h
 * @author
 * @version 0.0.1
 * @date    2025-03-05
 * *****************************************************************************
 * @remarks
 ******************************************************************************/

#ifndef YY_TREE_H
#define YY_TREE_H

#include <algorithm>
#include <list>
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

        // 瑙ｅ紩鐢ㄦ搷浣滅
        Ptr operator*() const { return current; }

        // 鍓嶇疆閫掑鎿嶄綔绗?        Iterator& operator++()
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

        // 鍚庣疆閫掑鎿嶄綔绗?        Iterator operator++( int )
        {
            Iterator temp = *this;
            ++( *this );
            return temp;
        }

        // 鐩哥瓑姣旇緝鎿嶄綔绗?        bool operator==( const Iterator& other ) const
        {
            return current == other.current;
        }

        // 涓嶇瓑姣旇緝鎿嶄綔绗?        bool operator!=( const Iterator& other ) const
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

    // 棰勫垎閰嶅瓙鑺傜偣鏁伴噺
    void Reserve( int size ) { children_.reserve( size ); }

    // 娣诲姞瀛愯妭鐐?    void AddChild( Ptr child ) { children_.emplace_back( child ); }

    Ptr AddChild( const Key& key, const Value& value )
    {
        Ptr p = std::make_shared<TreeType>( key, value );
        children_.emplace_back( p );
        return p;
    }

    // 鍒犻櫎瀛愯妭鐐?    void RemoveChild( const Key& key )
    {
        children_.erase( std::remove_if( children_.begin(),
                                         children_.end(),
                                         [ &key ]( const Ptr& child )
                                         { return child->key_ == key; } ),
                         children_.end() );
    }

    // 娓呴櫎鎵€鏈夊瓙鑺傜偣
    void Clear() { children_.clear(); }

    // 鑾峰彇key
    const Key& GetKey() const { return key_; }

    // 鑾峰彇value
    const Value& GetValue() const { return value_; }

    // 鑾峰彇瀛愯妭鐐?    std::vector<Ptr> GetChildren() { return children_; };

    // 鏄惁鏈夊瓙鑺傜偣
    bool HaveChildren() { return !children_.empty(); }

    // 璁剧疆value
    void SetValue( const Value& value ) { value_ = value; }

    //=========================================================================
    static Ptr GetTreeNode( const Key& key, const Value& value )
    {
        return std::make_shared<TreeType>( key, value );
    }

    // 鍏ㄥ眬鎼滅储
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

    // 鍏ㄥ眬鍒犻櫎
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

    // 杩唬鍣ㄥ紑濮?    Iterator begin() { return Iterator( std::make_shared<TreeType>( *this ) ); }

    // 杩唬鍣ㄧ粨鏉?    Iterator end() { return Iterator(); }

private:
    Key key_;
    Value value_;
    std::vector<Ptr> children_;
};

#endif  // YY_TREE_H
