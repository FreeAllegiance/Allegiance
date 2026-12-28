#ifndef _ORDERPICK_H_
#define _ORDERPICK_H_

// "Give an order" for a ship in Teams: the player picks the target on the map next. The map may have to open for that, and its picture and the
// ship's can change places in the next frame. Both drop a ship that is picked already, so the pick waits here until the pictures stand still.
class OrderPick
{
private:
    int m_id = -1;

public:
    void Start(int id)      { m_id = id; }
    bool IsWaiting() const  { return m_id >= 0; }

    // Every frame. bMap: the map of a sector shows. bStill: its picture is where it stays. The ship, once only, or -1. Without a map there is
    // nothing to pick a target on, so the ship is forgotten.
    int Take(bool bMap, bool bStill)
    {
        if (m_id < 0 || (bMap && !bStill))
            return -1;
        const int id = bMap ? m_id : -1;
        m_id = -1;
        return id;
    }
};

#endif
