/*
**  Copyright (C) 1999 Microsoft Corporation. All Rights Reserved.
**
**  File:	GetKeyCondition.cpp
**
**  Author:  
**
**  Description:
**      Implementation of the training library "GetKeyCondition" interface.
**
**  History:
*/
#include    "pch.h"
#include    "GetKeyCondition.h"
#include    "TrainingMission.h"

namespace Training
{
    //------------------------------------------------------------------------------
    // global variabes
    //------------------------------------------------------------------------------
    extern TrainingMission*    g_pMission;

    //------------------------------------------------------------------------------
    // class methods
    //------------------------------------------------------------------------------
    /* void */  GetKeyCondition::GetKeyCondition (TrekKey key) :
    m_key (key),
    m_pressed (false)
    {
    }

    //------------------------------------------------------------------------------
    /* void */  GetKeyCondition::~GetKeyCondition (void)
    {
    }

    //------------------------------------------------------------------------------
    bool        GetKeyCondition::Start (void)
    {
        g_pMission->AddKeyCondition (this);
        m_pressed = false;
        m_waiting = true;
        return false;
    }

    //------------------------------------------------------------------------------
    bool        GetKeyCondition::Evaluate (void)
    {
        bool    result = m_pressed;
        m_pressed = false;
        m_waiting = m_waiting && !result;
        return result;
    }

    //------------------------------------------------------------------------------
    void        GetKeyCondition::KeyPressed (TrekKey key)
    {
        // The nearest enemy is an enemy too, and some players have a key only for that one. Where a lesson goes on with the Space bar,
        // some voices say the End key.
        if (key == m_key || (m_key == TK_TargetEnemy && key == TK_TargetEnemyNearest) || (m_key == TK_FireBooster && key == TK_CommandFinishTM))
            m_pressed = true;
    }

    //------------------------------------------------------------------------------
}
