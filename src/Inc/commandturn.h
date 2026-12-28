#ifndef _COMMANDTURN_H_
#define _COMMANDTURN_H_

#include <algorithm>
#include <cmath>

// How far the player has turned and tilted the map of the command view (F3), with the middle mouse button held (OrientCommandView in
// src/WinTrek/WinTrek.cpp). It takes plain values and needs only the standard library, so tests can call it. Angles are in radians.

struct CommandDirection
{
    float x = 0.0f, y = 0.0f, z = 0.0f;
};

class CommandTurn
{
private:
    float m_turn = 0.0f;    // around the line that stands on the sector's plane
    float m_tilt = 0.0f;    // away from what the view starts with

    static constexpr float c_half = 3.14159265f;    // half a turn

    CommandDirection Turned(float y, float z) const
    {
        CommandDirection direction;
        direction.x = -std::sin(m_turn) * y;
        direction.y = std::cos(m_turn) * y;
        direction.z = z;
        return direction;
    }

public:
    void Reset() { m_turn = m_tilt = 0.0f; }

    // tilt is what the view starts with: 0 looks straight down, a quarter turn looks along the plane, and half a turn straight up from under it.
    // right and up are how far the mouse moved, in heights of the window: the map follows the hand, and half a height is a quarter turn.
    void Move(float tilt, float right, float up)
    {
        m_turn = std::remainder(m_turn - right * c_half, 2.0f * c_half);
        m_tilt = std::min(std::max(tilt + m_tilt + up * c_half, 0.0f), c_half) - tilt;
    }

    CommandDirection GetForward(float tilt) const   { return Turned(std::sin(tilt + m_tilt), -std::cos(tilt + m_tilt)); }
    CommandDirection GetUp(float tilt) const        { return Turned(std::cos(tilt + m_tilt), std::sin(tilt + m_tilt)); }
};

#endif
