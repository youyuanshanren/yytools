/**
 * Copyright (c) Chengdu HSAE
 * All rights reserved.
 *------------------------------------------------------------------------------
 * \file sigslot.cpp
 * \brief
 *------------------------------------------------------------------------------
 * \author WangYongliang:  youyuanshanren@163.com
 * \date   2020-10-15
 *******************************************************************************/

#include "sigslot.h"

// using namespace WYL;

struct SlotInfo
{
    SlotInfo(uint i, Task& t, TaskThreadPool* p = nullptr)
        : id(i)
        , task(t)
        , pool(p)
    {}

    uint id;
    Task task;
    TaskThreadPool* pool;
};

#define Make_SharedPtr make_shared<SlotInfo>

CSignalSlot& CSignalSlot::GetSignalSlot()
{
    static CSignalSlot slot;
    return slot;
}

void CSignalSlot::Connect(uint sigId, Task& task, TaskThreadPool* p)
{
    lock_guard<mutex> guard(_mutex);
    _map[sigId] = Make_SharedPtr(sigId, task, p);
}

void CSignalSlot::Emit(uint sigId)
{
    SlotInfoPrt ptr;
    {
        lock_guard<mutex> guard(_mutex);
        auto it = _map.find(sigId);
        if (it != _map.end())
        {
            ptr = it->second;
        }
    }

    if (ptr)
    {
        if (ptr->pool != nullptr)
        {
            // queue task
            ptr->pool->PushBack(ptr->task);
        }
        else
        {
            // direct do something
            ptr->task();
        }
    }
}

void CSignalSlot::Emit(const SigalIdList& sigList)
{
    for (auto& item : sigList)
    {
        Emit(item);
    }
}

// void CSignalSlot::Emit( uint sigGroupId, const SigalIdList& sigList )
//{
// }

//===========================================
