#ifndef _TEAMFILTER_H_
#define _TEAMFILTER_H_

constexpr bool c_bTeamFilters = true;
enum class TeamFilter { Ours, Everyone, Drones };

inline bool InTeamFilter(TeamFilter filter, bool ours, bool human, bool visible, bool request, bool canReview,
                         bool on = c_bTeamFilters)
{
    if (request)
        return canReview && (!on || (ours && filter != TeamFilter::Drones));
    return visible && (!on || filter == TeamFilter::Everyone || (ours && (filter == TeamFilter::Ours || !human)));
}

inline bool CanPickTeamRow(int clicked, int listedSide, int currentSide, bool listed, bool allowed)
{
    return clicked >= 0 && listed && allowed && listedSide == currentSide;
}

#endif
