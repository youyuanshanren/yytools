/**
 * Copyright (c) Chengdu HSAE
 * All rights reserved.
 *------------------------------------------------------------------------------
 * \file sigslot.h
 * \brief signal and slot
 *------------------------------------------------------------------------------
 * \author WangYongliang:  youyuanshanren@163.com
 * \date   2020-10-15
 *******************************************************************************/
#pragma once

#include <functional>
#include <iostream>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "task_thread_pool.h"

using namespace std;

#define signals public
#define slots

typedef function<void()> Task;
typedef list<uint> SigalIdList;

struct SlotInfo;
typedef shared_ptr<SlotInfo> SlotInfoPrt;

class TaskThreadPool;

class CSignalSlot
{
public:
    static CSignalSlot& GetSignalSlot();

    void Connect(uint sigId, Task& task,
                 TaskThreadPool* p = &GET_THREAD_POOL());
    void Emit(uint sigid);
    void Emit(const SigalIdList& sigList);

    // bool Connect( uint sigGroupId, const SigalIdList& list, Task&& task,
    // TaskThreadPool* p = nullptr ); void Emit( uint sigGroupId, const
    // SigalIdList& sigList );

protected:
    CSignalSlot() = default;
    ~CSignalSlot() = default;

private:
    map<uint, SlotInfoPrt> _map;
    mutex _mutex;
};

template <typename Signature>
class Signal;

template <typename Ret, typename... Args>
class Signal<Ret(Args...)> final
{
    using Slot = std::function<void(Args&&...)>;

public:
    Signal() = default;

    void connect(const Slot& slot) { slots_.push_back(slot); }

    void emit(Args&&... args)
    {
        for (auto& slot : slots_)
        {
            slot(std::forward<Args>(args)...);
        }
    }

private:
    std::vector<Slot> slots_;
};

// template <typename Ret, typename Class, typename... Args>
// class Signal<Ret ( Class::* )( Args... )> final
//{
//     using Slot = std::function<void ( Class::* )( Args&&... )>;

// public:
//     Signal() {}

//    void connect( const Slot& slot )
//    {
//        slots_.push_back( slot );
//    }

//    void emit( Args&&... args )
//    {
//        for ( auto& slot : slots_ )
//        {
//            slot( std::forward<Args>( args )... );
//        }
//    }

// private:
//     std::vector<Slot> slots_;
// };l

// #define Emit
#define slots
#define signals public

// #define Connect(sender, signal, slot) ((sender)->signal.bind(slot))

template <typename... Args>
class Slot1
{
public:
    using OnFunc = std::function<void(Args&&...)>;

    explicit Slot1(const OnFunc& func)
        : m_func(func)
    {
        // Do nothing
    }

    void exec(Args&&... args) { m_func(std::forward<Args>(args)...); }

private:
    OnFunc m_func = nullptr;
};

// template<typename... Args>
// class Signal1
//{
// public:
//     using SlotPtr = std::shared_ptr<Slot1<Args&&...>>;
//     using OnFunc = std::function<void(Args&&...)>;

//    void bind(const OnFunc& func)
//    {
//        m_slotVec.push_back(SlotPtr(new Slot1<Args&&...>(func)));
//    }

//    void operator()(Args&&... args)
//    {
//        for (auto& iter : m_slotVec)
//        {
//            iter->exec(std::forward<Args>(args)...);
//        }
//    }

// private:
//     std::vector<SlotPtr> m_slotVec;
// };
