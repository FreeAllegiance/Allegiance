#ifndef _PILOTMARKS_H_
#define _PILOTMARKS_H_

constexpr bool c_bPilotMarks = true;

struct PilotMarks {
    int activity = 0;
    int role = 0;
};

inline PilotMarks GetPilotMarks(int state, bool human, bool asking, bool lobby, bool old,
                                bool leader, bool host, bool enabled = c_bPilotMarks)
{
    PilotMarks marks;
    if (!enabled || !human || asking)
        return marks;

    if (!lobby && !old) {
        switch (state) {
            case 2: marks.activity = 1; break; // docked
            case 3: marks.activity = 2; break; // flying
            case 5: marks.activity = 3; break; // turret
            case 4: marks.activity = 4; break; // watching
        }
    }
    marks.role = host ? 6 : leader && !lobby ? 5 : 0;
    return marks;
}

#endif
