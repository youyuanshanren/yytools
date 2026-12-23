/************************************************************************
 * @copyright Copyright (c) 2025
 *            All rights reserved.
 * **********************************************************************
 * @brief   通用树节点模板：基于 std::shared_ptr 的多叉树与深度优先遍历
 *          YTreeNode<Key, Value> 表示一个节点，节点持有键值对与一组子节点；
 *          内部提供非递归 DFS 迭代器（前序遍历），并提供按键查找、
 *          按键删除等静态辅助函数。
 * @file    tree.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2025-03-05
 * **********************************************************************
 * @remarks
 * - 纯头文件模板实现，不建 .cpp；不引入任何第三方依赖。
 * - 节点以 std::shared_ptr 持有父子关系，析构时自动级联释放子树，
 *   循环引用需调用方自行避免。
 * - 遍历器 YIterator 采用显式栈实现前序（先根）遍历，迭代器自增不会修改
 *   树结构；begin() 以根节点副本作为遍历起点，end() 为空迭代器。
 * - 子节点在 vector 中的插入顺序即遍历顺序（逆序入栈保证出栈为正序）。
 * - findNode / removeNode 为递归实现，深度等于树高，超深树需注意栈深度。
 * - 键的查找依赖 operator== 的可比较性；键重复时 findNode 返回最先命中的
 *   那个节点，removeNode 会删除整棵子树中所有同名键的节点。
 ************************************************************************/

#ifndef TREE_H
#define TREE_H

#include <algorithm>
#include <memory>
#include <vector>

template <typename Key, typename Value>
class YTreeNode
{
public:
    using TreeType = YTreeNode<Key, Value>;
    using Ptr      = std::shared_ptr<TreeType>;

    class YIterator
    {
    public:
        /************************************************************************
         * @brief   以指定根节点构造遍历迭代器
         * @param   root 作为遍历起点的根节点指针
         * **********************************************************************
         * @remarks
         ************************************************************************/
        explicit YIterator( Ptr root )
            : current( root )
        {
            if ( current )
            {
                stack.push_back( current );
            }
        }

        /************************************************************************
         * @brief   默认构造一个空的结束迭代器
         * **********************************************************************
         * @remarks
         ************************************************************************/
        YIterator()
            : current( nullptr )
        {
        }

        // 解引用操作符
        Ptr operator*() const { return current; }

        // 前置递增操作符
        YIterator& operator++()
        {
            if ( !stack.empty() )
            {
                /************************************************************************
                 * @brief   取出遍历栈顶节点作为当前待处理节点
                 * **********************************************************************
                 * @remarks
                 * 前置递增操作符中弹出栈顶前的取栈顶步骤
                 * 解引用操作符用于返回当前节点
                 ************************************************************************/
                Ptr top = stack.back();

                /************************************************************************
                 * @brief   从遍历栈中弹出已访问的栈顶节点
                 * **********************************************************************
                 * @remarks
                 * 前置递增操作符中的实现步骤
                 * 解引用操作符用于返回当前节点
                 ************************************************************************/
                stack.pop_back();
                for ( auto it = top->children_.rbegin();
                      it != top->children_.rend();
                      ++it )
                {
                    /************************************************************************
                     * @brief   按逆序将子节点压入遍历栈
                     * **********************************************************************
                     * @remarks
                     * 逆序入栈使出栈顺序符合先序排列
                     ************************************************************************/
                    stack.push_back( *it );
                }
                if ( !stack.empty() )
                {
                    /************************************************************************
                     * @brief   将当前节点更新为新的栈顶节点
                     * **********************************************************************
                     * @remarks
                     * 栈为空时当前节点置空，表示遍历结束
                     ************************************************************************/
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
        YIterator operator++( int )
        {
            YIterator temp = *this;
            ++( *this );
            return temp;
        }

        // 相等比较操作符
        bool operator==( const YIterator& other ) const
        {
            return current == other.current;
        }

        // 不等比较操作符
        bool operator!=( const YIterator& other ) const
        {
            return !( *this == other );
        }

    private:
        Ptr current;
        std::vector<Ptr> stack;
    };

    /************************************************************************
     * @brief   以指定的 key 和 value 构造树节点
     * @param   key 节点键
     * @param   value 节点值
     * **********************************************************************
     * @remarks
     ************************************************************************/
    YTreeNode( const Key& key, const Value& value )
        : key_( key )
        , value_( value )
    {
    }

    /************************************************************************
     * @brief   预分配子节点的存储容量
     * @param   size 预分配的子节点数量
     * **********************************************************************
     * @remarks
     ************************************************************************/
    void reserve( int size ) { children_.reserve( size ); }

    /************************************************************************
     * @brief   添加一个已有的子节点
     * @param   child 待添加的子节点指针
     * **********************************************************************
     * @remarks
     * 添加前可先调用 reserve 预分配子节点数量
     ************************************************************************/
    void addChild( Ptr child ) { children_.emplace_back( child ); }

    /************************************************************************
     * @brief   创建并添加一个新的子节点
     * @param   key 子节点键
     * @param   value 子节点值
     * @return  新建子节点的共享指针
     * **********************************************************************
     * @remarks
     * 添加前可先调用 reserve 预分配子节点数量
     ************************************************************************/
    Ptr addChild( const Key& key, const Value& value )
    {
        Ptr p = std::make_shared<TreeType>( key, value );
        children_.emplace_back( p );
        return p;
    }

    /************************************************************************
     * @brief   删除指定 key 的直接子节点
     * @param   key 待删除子节点的键
     * **********************************************************************
     * @remarks
     * 仅从当前节点的直接子节点中删除，不递归到更深层级
     ************************************************************************/
    void removeChild( const Key& key )
    {
        children_.erase( std::remove_if( children_.begin(),
                                         children_.end(),
                                         [ &key ]( const Ptr& child )
                                         { return child->key_ == key; } ),
                         children_.end() );
    }

    /************************************************************************
     * @brief   清除当前节点的所有子节点
     * **********************************************************************
     * @remarks
     ************************************************************************/
    void clear() { children_.clear(); }

    /************************************************************************
     * @brief   获取节点的 key
     * @return  节点键的常量引用
     * **********************************************************************
     * @remarks
     ************************************************************************/
    const Key& getKey() const { return key_; }

    /************************************************************************
     * @brief   获取节点的 value
     * @return  节点值的常量引用
     * **********************************************************************
     * @remarks
     ************************************************************************/
    const Value& getValue() const { return value_; }

    // 获取子节点
    std::vector<Ptr> getChildren() { return children_; };

    /************************************************************************
     * @brief   判断当前节点是否拥有子节点
     * @return  true 表示至少有一个子节点；false 表示没有子节点
     * **********************************************************************
     * @remarks
     ************************************************************************/
    bool haveChildren() { return !children_.empty(); }

    /************************************************************************
     * @brief   设置节点的 value
     * @param   value 新的节点值
     * **********************************************************************
     * @remarks
     ************************************************************************/
    void SetValue( const Value& value ) { value_ = value; }

    //=========================================================================

    /************************************************************************
     * @brief   创建一个新的树节点
     * @param   key 节点键
     * @param   value 节点值
     * @return  新建节点的共享指针
     * **********************************************************************
     * @remarks
     ************************************************************************/
    static Ptr getTreeNode( const Key& key, const Value& value )
    {
        return std::make_shared<TreeType>( key, value );
    }

    /************************************************************************
     * @brief   全局递归搜索指定 key 的节点
     * @param   root 搜索起始的根节点指针
     * @param   key 要查找的节点键
     * @return  找到的节点指针；未找到时返回 nullptr
     * **********************************************************************
     * @remarks
     * 从根节点开始深度优先遍历所有子节点
     ************************************************************************/
    static Ptr findNode( const Ptr root, const Key& key )
    {
        if ( root->key_ == key )
        {
            return root;
        }

        for ( const auto& child : root->children_ )
        {
            Ptr result = findNode( child, key );
            if ( result )
            {
                return result;
            }
        }
        return nullptr;
    }

    /************************************************************************
     * @brief   全局递归删除指定 key 的节点
     * @param   root 根节点指针，按引用传递以便删除根时置空
     * @param   key 待删除节点的键
     * @return  true 表示成功删除；false 表示根节点为空或未找到目标节点
     * **********************************************************************
     * @remarks
     * 先匹配根节点及其直接子节点，再递归到各子树中查找
     ************************************************************************/
    static bool removeNode( Ptr& root, const Key& key )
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
            if ( removeNode( child, key ) )
            {
                return true;
            }
        }

        return false;
    }

    /************************************************************************
     * @brief   返回遍历的起始迭代器
     * @return  指向当前节点副本的迭代器
     * **********************************************************************
     * @remarks
     * 每次 begin 都会基于当前节点复制出一份新的遍历
     ************************************************************************/
    YIterator begin()
    {
        return YIterator( std::make_shared<TreeType>( *this ) );
    }

    /************************************************************************
     * @brief   返回遍历的结束迭代器
     * @return  默认的空迭代器
     * **********************************************************************
     * @remarks
     ************************************************************************/
    YIterator end() { return YIterator(); }

private:
    Key key_;
    Value value_;
    std::vector<Ptr> children_;
};

#if 0  // 测试
#include <iostream>

/************************************************************************
 * @brief   YTreeNode 的示例用法函数
 * @return  示例函数返回值 0
 * **********************************************************************
 * @remarks
 * 位于 #if 0 测试块中，不参与正常编译
 ************************************************************************/
int test()
{
    auto root        = YTreeNode<std::string, int>::getTreeNode( "root", 0 );
    auto child1      = root->addChild( "child1", 1 );
    auto child2      = root->addChild( "child2", 2 );
    auto grandChild1 = child1->addChild( "grandChild1", 3 );

    for ( auto noot : *root )
    {
        std::cout << noot->getKey() << "  " << noot->getValue() << "\n";
    }

    // 查找节点
    auto foundNode =
        YTreeNode<std::string, int>::findNode( root, "grandChild1" );
    if ( foundNode )
    {
        std::cout << "Found: " << foundNode->getKey()
                  << ", Value: " << foundNode->getValue() << std::endl;
    }
    else
    {
        std::cout << "Not Found" << std::endl;
    }

    // 删除节点
    bool isRemoved = YTreeNode<std::string, int>::removeNode( root, "child1" );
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
