#include "pch.h"
#include "cmdview.h"
#include "teamcolor.h"

#include <button.h>
#include <controls.h>
#include <commandgrid.h>

#include "drawshape.h"

//////////////////////////////////////////////////////////////////////////////
//
// CommandGeo
//
//////////////////////////////////////////////////////////////////////////////
/*
float xMin, float yMin, 
                       float xMax, float yMax, 
*/
//Surface* top
CommandGeo::CommandGeo(float radius, float zGrid, int nSegments) 
    :
    m_vertices(
        4 * (nSegments + 1),
        4 * (nSegments + 1)
    ),
    m_indices(
        4 * (nSegments + 1),
        4 * (nSegments + 1)
    ),
    m_zGrid(zGrid),
    m_radius(radius),
    m_cSegments(nSegments)
    //m_top(top)
{
    int index = 0;
    float radius2 = radius * radius;

    for (int segment = 0; segment <= nSegments; segment++) 
    {
        float x = (((float)segment / (float)nSegments) - 0.5f) * 2.0f * radius;

        float yMax = (float)sqrt(radius2 - x * x);
        float yMin = -yMax;

        const Color& color = (segment%5 == 0) ? s_colorGridMajor : s_colorGrid;
        
        //Vertical lines
        m_indices.Set(index, index);
        m_vertices.Set(
            index, 
            VertexL(
                x,
                yMin,
                zGrid,
                color.R(),
                color.G(),
                color.B(),
                1,
                0,
                0
            )
        );
        index++;
        
        m_indices.Set(index, index);
        m_vertices.Set(
            index,
            VertexL(
                x,
                yMax,
                zGrid,
                color.R(),
                color.G(),
                color.B(),
                1,
                0,
                0
            )
        );
        index++;

        //Horizontal lines
        m_indices.Set(index, index);
        m_vertices.Set(
            index,
            VertexL(
                yMin,
                x,
                zGrid,
                color.R(),
                color.G(),
                color.B(),
                1,
                0,
                0
            )
        );
        index++;
        
        m_indices.Set(index, index);
        m_vertices.Set(
            index,
            VertexL(
                yMax,
                x,
                zGrid,
                color.R(),
                color.G(),
                color.B(),
                1,
                0,
                0
            )
        );
        index++;
    }

    ZAssert(index == m_indices.GetCount());
}

// What is above or below the space that our radar covers has a weaker line to the ground. A ship that shows is seen by somebody, whatever its
// signature.
static const float c_outOfRadar = 0.45f;

bool CommandGeo::IsOutOfRadar(ImodelIGC* pmodel) const
{
    return pmodel->GetObjectType() != OT_ship && !m_light.IsCovered(pmodel->GetPosition());
}

void CommandGeo::DrawShips(Context* pcontext)
{

    assert (m_pcluster);

    int                 index = 0;
    TVector<VertexL>    vertices;
    TVector<WORD>       indices;
    const ModelListIGC* models = m_pcluster->GetPickableModels();

    assert (models);

    // Draw the ship for every model in the cluster

    ImodelIGC*  pmodelOrders[3] =
                { trekClient.GetShip()->GetCommandTarget(c_cmdCurrent),
                  trekClient.GetShip()->GetCommandTarget(c_cmdAccepted),
                  trekClient.GetShip()->GetCommandTarget(c_cmdQueued)
                };

    for (ModelLinkIGC* l = models->first(); (l != NULL); l = l->next())
    {
        ImodelIGC* pmodel = l->data();

        if (pmodel->GetVisibleF())
        {
            ObjectType    type = pmodel->GetObjectType();
            switch (type)
            {
            default:
            {
                if ((pmodel != pmodelOrders[0]) &&
                    (pmodel != pmodelOrders[1]) &&
                    (pmodel != pmodelOrders[2]))
                {
                    break;
                }
            }

            case OT_ship:
            case OT_station:
            case OT_asteroid:
            case OT_warp:
            {
                const Vector& vecPosition = pmodel->GetPosition();

                // Add a drop line for the ship
                Color color = vecPosition.Z() > m_zGrid ? s_colorDropLineUp : s_colorDropLineDown;
                if (IsOutOfRadar(pmodel))
                    color = color * c_outOfRadar;

                indices.PushEnd(index);
                vertices.PushEnd(VertexL(
                    vecPosition.X(),
                    vecPosition.Y(),
                    vecPosition.Z(),
                    color.R(),
                    color.G(),
                    color.B(),
                    1,
                    0,
                    0
                ));
                index++;

                indices.PushEnd(index);
                vertices.PushEnd(VertexL(
                    vecPosition.X(),
                    vecPosition.Y(),
                    m_zGrid,
                    color.R(),
                    color.G(),
                    color.B(),
                    1,
                    0,
                    0
                ));
                index++;

                // add some feet
                static int sizeFeet = 15;

                indices.PushEnd(index);
                vertices.PushEnd(VertexL(
                    vecPosition.X() + sizeFeet,
                    vecPosition.Y(),
                    m_zGrid,
                    s_colorFeet.R(),
                    s_colorFeet.G(),
                    s_colorFeet.B(),
                    1,
                    0,
                    0
                ));
                index++;

                indices.PushEnd(index);
                vertices.PushEnd(VertexL(
                    vecPosition.X() - sizeFeet,
                    vecPosition.Y(),
                    m_zGrid,
                    s_colorFeet.R(),
                    s_colorFeet.G(),
                    s_colorFeet.B(),
                    1,
                    0,
                    0
                ));
                index++;

                indices.PushEnd(index);
                vertices.PushEnd(VertexL(
                    vecPosition.X(),
                    vecPosition.Y() + sizeFeet,
                    m_zGrid,
                    s_colorFeet.R(),
                    s_colorFeet.G(),
                    s_colorFeet.B(),
                    1,
                    0,
                    0
                ));
                index++;

                indices.PushEnd(index);
                vertices.PushEnd(VertexL(
                    vecPosition.X(),
                    vecPosition.Y() - sizeFeet,
                    m_zGrid,
                    s_colorFeet.R(),
                    s_colorFeet.G(),
                    s_colorFeet.B(),
                    1,
                    0,
                    0
                ));
                index++;
            }
            }
        }
    }

    // draw the drop lines
    if (index)
        pcontext->DrawLines(vertices, indices);
}

//Student 7/18/2022 - indicate the original top of the sector, so it can be rotated and there still be a point of reference to discuss with teammates.
void CommandGeo::DrawTop(Context* pcontext)
{
    TRef<IEngineFont> pfont = TrekResources::HugeBoldFont();

    char* topString = "NORTH";
    float xShiftStr = pfont->GetTextExtent(topString).X();
    //float yShiftStr = pfont->GetHeight();
    

    //float yShiftArrow = m_top->GetSize().Y();
    //float xShiftArrow = m_top->GetSize().X();

    
    Point offset(0, 3 * m_radius / 4);
    //pcontext->DrawImage3D(m_top, s_colorNeutral, true, offset); //Something is going wrong with this image.
    
    offset.SetX(offset.X() - xShiftStr * 0.5f);

    pcontext->DrawString(pfont, s_colorNeutral, offset, topString);
}

// The route to draw is the route the ship will fly, so this is the same search the AI
// runs (FindRouteList): keep out of sectors the side has marked dangerous, prefer
// friendly space if the ship is running away, and give up each of those in turn rather
// than draw nothing.
static PathList* FindPathFrom(IclusterIGC*  pclusterOrigin,
                              const Vector& positionOrigin,
                              IsideIGC*     pside,
                              ImodelIGC*    ptarget,
                              bool          bCoward)
{
    return FindRouteList(pclusterOrigin, positionOrigin, pside, ptarget, bCoward);
}

// The route to draw for a ship.
//
// The first hop is not ours to choose. The AI picks one aleph when the plan is set and
// flies that leg to the end (GotoPlan::SetControls caches it in m_wpWarp), and the server
// tells us which one. Searching for it again from the ship's current position finds
// whichever aleph is cheapest from *here*, which stops being the one it committed to as
// soon as it has moved - and then we draw a route it was never going to fly. So take the
// committed hop as given and only search the remainder, starting from where that warp
// comes out.
static PathList* BuildRoute(IshipIGC*    pship,
                            IclusterIGC* pclusterOrigin,
                            ImodelIGC*   poriginModel,
                            IsideIGC*    pside,
                            ImodelIGC*   ptarget,
                            bool         bCoward)
{
    const Vector& positionOrigin = poriginModel->GetPosition();

    IwarpIGC* pwarpCommitted = pship->GetWaypointWarp();

    // Only meaningful for the ship itself (not a ripcord model), and only while it is
    // still in the cluster that warp leaves from - once through, the server picks again.
    if ((poriginModel != (ImodelIGC*)pship) ||
        (pwarpCommitted == NULL) ||
        (pwarpCommitted->GetCluster() != pclusterOrigin))
    {
        return FindPathFrom(pclusterOrigin, positionOrigin, pside, ptarget, bCoward);
    }

    IwarpIGC*    pwarpExit    = pwarpCommitted->GetDestination();
    IclusterIGC* pclusterNext = pwarpExit ? pwarpExit->GetCluster() : NULL;

    if (pclusterNext == NULL)
        return FindPathFrom(pclusterOrigin, positionOrigin, pside, ptarget, bCoward);

    PathList* ppath;

    if (pclusterNext == ptarget->GetCluster())
    {
        // The committed hop lands on the target: nothing further to search.
        ppath = new PathList;
    }
    else
    {
        ppath = FindPathFrom(pclusterNext, pwarpExit->GetPosition(), pside, ptarget, bCoward);

        // We know the leg it is flying but cannot see a way on from the far side. Drawing
        // the rest would be invention, so draw nothing.
        if (ppath == NULL)
            return NULL;
    }

    PathLink* plFirst = new PathLink;
    Path&     pathFirst = plFirst->data();

    pathFirst.pwarpStart = pwarpCommitted;
    pathFirst.pwarp      = pwarpCommitted;
    pathFirst.distance   = (pwarpCommitted->GetPosition() - positionOrigin).Length();
    pathFirst.pprev      = NULL;

    ppath->first(plFirst);

    // pwarpStart names the first warp of the whole route, so the searched remainder needs
    // correcting now that it has a hop in front of it.
    for (PathLink* plink = ppath->first(); plink != NULL; plink = plink->next())
        plink->data().pwarpStart = pwarpCommitted;

    return ppath;
}

void CommandGeo::DrawSelectedPaths(Context* pcontext)
{
    const ShipListIGC* pselected = GetWindow()->GetConsoleImage()->GetSubjects();
    if (pselected == NULL)
    {
        return;
    }
    ShipLinkIGC* pshipLink = pselected->first();
    IsideIGC* psideMine = trekClient.GetShip()->GetSide();

    while (pshipLink != NULL) {
        IshipIGC* pship = pshipLink->data();
        IsideIGC* pside = pship->GetSide();

        bool bAllied = (pside == psideMine) || IsideIGC::AlliedSides(pside, psideMine);

        if (bAllied)
        {
            bool        bCoward = (pship->GetPilotType() < c_ptCarrier);

            // Get target and validate.
            //
            // What a ship flies is c_cmdPlan - CshipIGC::ResetWaypoint builds m_gotoplan
            // from that slot - and it is not always the standing order. A miner that fills
            // up keeps "mine that rock" as its accepted order while its plan diverts it to a
            // base to unload, so drawing c_cmdAccepted drew a line to the rock while the ship
            // flew to the base. Fall back to the standing order for a ship with no plan of
            // its own, which is any player not on autopilot.
            ImodelIGC* ptarget = pship->GetCommandTarget(c_cmdPlan);
            if (!ptarget)
                ptarget = pship->GetCommandTarget(c_cmdAccepted);

            if (!ptarget)
            {
                pshipLink = pshipLink->next();
                continue;
            }

            // Determine origin model based on ripcord state
            ImodelIGC* poriginModel = pship->fRipcordActive() ? pship->GetRipcordModel() : pship;
            assert(poriginModel);

            // A ripcording ship whose model is the ship itself is the stand-in the client
            // falls back to when it was not told what the ship is ripcording to (an enemy
            // teleport we have never scouted). There is no arrival point to draw from then,
            // only the fact that it is ripping - and drawing from where the ship is standing
            // would show it flying a leg it is about to teleport out of.
            if (pship->fRipcordActive() && (poriginModel == (ImodelIGC*)pship))
            {
                pshipLink = pshipLink->next();
                continue;
            }

            // Get cluster information
            IclusterIGC* poriginModelCluster = poriginModel->GetCluster();

            if (!poriginModelCluster && (poriginModel->GetObjectType() == OT_ship))
            {
                // A ship outside the sector we are viewing has no cluster on the client:
                // the server only sends ship updates to the players flying in that sector
                // (CFSShip::SetCluster -> GetGroupSectorFlying). Its sector is still known,
                // because ShipStatus is broadcast for every ship on the side
                // (FM_S_SHIP_STATUS), and drones are given a PlayerInfo just like players.
                PlayerInfo* ppi = (PlayerInfo*)((IshipIGC*)poriginModel)->GetPrivateData();
                if (ppi && (ppi->LastSeenSector() != NA))
                {
                    poriginModelCluster = trekClient.GetCore()->GetCluster(ppi->LastSeenSector());
                }
            }

            IclusterIGC* ptargetCluster = ptarget->GetCluster();

            if (!poriginModelCluster)
            {
                // Selected ship is docked, or we have never been told where it is.
                pshipLink = pshipLink->next();
                continue;
            }

            ImodelIGC* pmodelOrigin = NULL;
            ImodelIGC* pmodelDest = NULL;

            // ===== CASE ANALYSIS AND LOGIC =====

            bool bOriginModelInOurCluster = (poriginModelCluster == m_pcluster);
            bool bTargetInOurCluster = (ptargetCluster == m_pcluster);

            if (bOriginModelInOurCluster && bTargetInOurCluster)
            {
                // CASE 1: Both origin model and target in our cluster
                // Draw line between origin model and target
                pmodelOrigin = poriginModel;
                pmodelDest = ptarget;
            }
            else if (bOriginModelInOurCluster && !bTargetInOurCluster)
            {
                // CASE 2: Origin model in our cluster, target not in our cluster.
                // Draw from the origin out to the warp it would leave through. While
                // ripcording that origin is the teleport it is about to arrive at, and the
                // leg out of this sector is exactly what it will fly next. A rip whose
                // teleport we do not know was dropped above, so there is always a route here.
                PathList* ppath = BuildRoute(pship, poriginModelCluster, poriginModel, pside, ptarget, bCoward);
                if (ppath && ppath->first())
                {
                    pmodelOrigin = poriginModel;
                    pmodelDest = ppath->first()->data().pwarp;
                }
                delete ppath;
            }
            else if (!bOriginModelInOurCluster && bTargetInOurCluster)
            {
                // CASES 3 & 5: Origin model not in our cluster, target in our cluster.
                // Find the warp through which the origin model enters our cluster and
                // draw from there to the target.
                PathList* ppath = BuildRoute(pship, poriginModelCluster, poriginModel, pside, ptarget, bCoward);
                if (ppath)
                {
                    for (PathLink* plink = ppath->first(); plink != NULL; plink = plink->next())
                    {
                        IwarpIGC* pwarpDest = plink->data().pwarp->GetDestination();

                        if (pwarpDest && (pwarpDest->GetCluster() == m_pcluster))
                        {
                            pmodelOrigin = pwarpDest;
                            pmodelDest = ptarget;
                            break;
                        }
                    }

                    delete ppath;
                }
            }
            else
            {
                // CASES 4 & 6: Neither origin model nor target in our cluster.
                // Draw the leg that crosses our cluster, if the route passes through it:
                // from the warp it arrives at, to the warp it leaves by.
                PathList* ppath = BuildRoute(pship, poriginModelCluster, poriginModel, pside, ptarget, bCoward);
                if (ppath)
                {
                    IwarpIGC* pwarpEntryDest = NULL;
                    IwarpIGC* pwarpExit = NULL;

                    for (PathLink* plink = ppath->first(); plink != NULL; plink = plink->next())
                    {
                        IwarpIGC* pwarp = plink->data().pwarp;
                        IwarpIGC* pwarpDest = pwarp->GetDestination();

                        // The hop that lands in our cluster gives us the entry point...
                        if (!pwarpEntryDest && pwarpDest && (pwarpDest->GetCluster() == m_pcluster))
                        {
                            pwarpEntryDest = pwarpDest;
                            continue;
                        }

                        // ...and the next hop, leaving our cluster, gives us the exit point.
                        if (pwarpEntryDest && (pwarp->GetCluster() == m_pcluster))
                        {
                            pwarpExit = pwarp;
                            break;
                        }
                    }

                    if (pwarpEntryDest && pwarpExit)
                    {
                        pmodelOrigin = pwarpEntryDest;
                        pmodelDest = pwarpExit;
                    }

                    delete ppath;
                }
            }

            // ===== DRAW THE PATH =====
            if (pmodelOrigin && pmodelDest && pmodelOrigin != pmodelDest)
            {
                Vector vOriginPos = pmodelOrigin->GetPosition();
                Vector vDestPos = pmodelDest->GetPosition();

                TVector<VertexL> lineVerts(2);
                TVector<WORD> lineInds(2);

                Color lineColor = pside ? GetTeamColor(pside) : Color::White();

                if (GetWindow()->IsModernHUD())
                {
                    DrawModernPath(pcontext, vOriginPos, vDestPos, lineColor);
                    pshipLink = pshipLink->next();
                    continue;
                }

                lineVerts.Set(0, VertexL(vOriginPos, lineColor));
                lineVerts.Set(1, VertexL(vDestPos, lineColor));
                lineInds.Set(0, 0);
                lineInds.Set(1, 1);

                pcontext->PushState();
                pcontext->SetBlendMode(BlendModeAdd);
                pcontext->SetLineWidth(2.0f, true);
                pcontext->DrawLines(lineVerts, lineInds);
                pcontext->SetLineWidth(1.0f, true);
                pcontext->PopState();
            }
        }

        pshipLink = pshipLink->next();
    }
}

//////////////////////////////////////////////////////////////////////////////
//
// The Modern style
//
//////////////////////////////////////////////////////////////////////////////

namespace {
    class ColoredLines {
    private:
        std::vector<VertexL>    m_vertices;
        std::vector<MeshIndex>  m_indices;

    public:
        void Reserve(size_t cLines)
        {
            m_vertices.reserve(2 * cLines);
            m_indices.reserve(2 * cLines);
        }

        void Add(const Vector& start, const Vector& end, const Color& color)
        {
            for (const Vector& each : { start, end }) {
                m_indices.push_back((MeshIndex)m_vertices.size());
                m_vertices.push_back(VertexL(each, color));
            }
        }

        // They can be seen through, and don't hide each other.
        void Draw(Context* pcontext, float width) const
        {
            if (m_vertices.empty())
                return;
            pcontext->PushState();
            pcontext->SetTexture(NULL);
            pcontext->SetShadeMode(ShadeModeFlat);
            pcontext->SetBlendMode(BlendModeSourceAlpha);
            pcontext->SetZWrite(false);
            pcontext->SetLineWidth(width);
            pcontext->DrawLines(m_vertices.data(), (int)m_vertices.size(), m_indices.data(), (int)m_indices.size());
            pcontext->PopState();
        }
    };

    // The grid of the ground. It only changes with the colors
    struct ModernGrid {
        bool            bOriginalColors;
        ColoredLines    lines[4];           // for each kind of line
    };

    Color WithAlpha(const ShapeColor& color, float alpha)
    {
        return Color(color.red, color.green, color.blue, alpha);
    }

    // edge and grid in Artwork/global/colors.lua and colors_original.lua
    ShapeColor GetEdgeShapeColor() { return MakeShapeColor(UiEngine::IsOriginalColors() ? 0xb46941 : 0x2b8d92); }
    ShapeColor GetGridShapeColor() { return MakeShapeColor(UiEngine::IsOriginalColors() ? 0x835539 : 0x1c6a70); }

    float GetWindowScale()
    {
        const Rect rect = GetWindow()->GetViewport()->GetViewRect()->GetValue();
        return std::max(1.0f, GetAimScale(rect.XSize(), rect.YSize()));
    }
}

float CommandGeo::GetLineScale() const
{
    return GetWindowScale();
}

float CommandGeo::GetCameraDistance(const Vector& position) const
{
    return (GetWindow()->GetCamera()->GetPosition() - position).Length();
}

Color CommandGeo::GetDropLineColor(bool bUp)
{
    if (!GetWindow()->IsModernHUD())
        return bUp ? s_colorDropLineUp : s_colorDropLineDown;
    return bUp ? WithAlpha(GetAccentShapeColor(), 0.75f) : WithAlpha(GetEdgeShapeColor(), 0.9f);
}

float CommandGeo::GetDropLineWidth()
{
    return GetWindow()->IsModernHUD() ? 1.2f * GetWindowScale() : 1.0f;
}

void CommandGeo::DrawModernGrid(Context* pcontext)
{
    std::shared_ptr<ModernGrid> pgrid = std::static_pointer_cast<ModernGrid>(m_pgridModern);
    if (!pgrid || pgrid->bOriginalColors != UiEngine::IsOriginalColors())
    {
        const Color colors[] = {
            WithAlpha(GetGridShapeColor(), 0.32f),
            WithAlpha(GetEdgeShapeColor(), 0.5f),
            WithAlpha(GetEdgeShapeColor(), 0.95f),
            WithAlpha(GetSoftShapeColor(1.0f), 0.8f),
        };
        static_assert(_countof(colors) == _countof(pgrid->lines), "a color for each kind of line");
        pgrid = std::make_shared<ModernGrid>();
        pgrid->bOriginalColors = UiEngine::IsOriginalColors();
        for (const GridLine& line : GetCommandGrid(m_radius, m_cSegments))
            pgrid->lines[(int)line.kind].Add(Vector(line.x1, line.y1, m_zGrid), Vector(line.x2, line.y2, m_zGrid), colors[(int)line.kind]);
        m_pgridModern = pgrid;
    }

    const float widths[] = { 1.0f, 1.2f, 1.8f, 1.8f };
    const float scale = GetLineScale();
    for (int i = 0; i < _countof(widths); ++i)
        pgrid->lines[i].Draw(pcontext, widths[i] * scale);
}

// For the same things as DrawShips
void CommandGeo::DrawModernDropLines(Context* pcontext)
{
    ColoredLines drops, feet;
    const size_t cModels = m_pcluster->GetPickableModels()->n();
    drops.Reserve(cModels);
    feet.Reserve(2 * cModels);
    const Color colorUp = GetDropLineColor(true), colorDown = GetDropLineColor(false);

    const ImodelIGC* pmodelOrders[] = {
        trekClient.GetShip()->GetCommandTarget(c_cmdCurrent),
        trekClient.GetShip()->GetCommandTarget(c_cmdAccepted),
        trekClient.GetShip()->GetCommandTarget(c_cmdQueued),
    };
    for (ModelLinkIGC* l = m_pcluster->GetPickableModels()->first(); (l != NULL); l = l->next())
    {
        ImodelIGC* pmodel = l->data();
        if (!pmodel->GetVisibleF())
            continue;
        const ObjectType type = pmodel->GetObjectType();
        if (type != OT_ship && type != OT_station && type != OT_asteroid && type != OT_warp
            && std::find(std::begin(pmodelOrders), std::end(pmodelOrders), pmodel) == std::end(pmodelOrders))
            continue;

        const Vector& position = pmodel->GetPosition();
        const Vector ground(position.X(), position.Y(), m_zGrid);
        Color color = position.Z() > m_zGrid ? colorUp : colorDown;
        if (IsOutOfRadar(pmodel))
            color = Color(color.R(), color.G(), color.B(), c_outOfRadar * color.A());
        drops.Add(position, ground, color);

        // a small cross where it stands, about as large on the screen from near and from far
        const float size = std::min(std::max(GetCameraDistance(ground) * 0.007f, 15.0f), 120.0f);
        feet.Add(ground + Vector(-size, 0.0f, 0.0f), ground + Vector(size, 0.0f, 0.0f), color);
        feet.Add(ground + Vector(0.0f, -size, 0.0f), ground + Vector(0.0f, size, 0.0f), color);
    }
    // where ships were seen last, without the cross
    GetSceneMarks(m_sceneMarks);
    for (const SceneMark& each : m_sceneMarks)
    {
        const Vector& position = each.mark.position;
        drops.Add(position, Vector(position.X(), position.Y(), m_zGrid), position.Z() > m_zGrid ? colorUp : colorDown);
    }
    drops.Draw(pcontext, GetDropLineWidth());
    feet.Draw(pcontext, 1.8f * GetLineScale());
}

void CommandGeo::DrawModernPath(Context* pcontext, const Vector& start, const Vector& end, const Color& color)
{
    const Vector way = end - start;
    const float length = way.Length();
    if (length <= 0.0f)
        return;
    const float dash = std::max(GetCameraDistance((start + end) * 0.5f) * 0.012f, 10.0f);
    ColoredLines lines;
    for (const auto& each : GetDashes(length, dash, dash * 0.7f, 500))
        lines.Add(start + way * (each.first / length), start + way * (each.second / length), color);
    lines.Draw(pcontext, 2.0f * GetLineScale());
}

void CommandGeo::Render(Context* pcontext)
{
    m_light.Draw(pcontext, m_pcluster, m_radius, m_zGrid, m_pcamera ? (Camera*)m_pcamera : GetWindow()->GetCamera());
    if (GetWindow()->IsModernHUD())
    {
        DrawModernGrid(pcontext);
        DrawModernDropLines(pcontext);
        DrawSelectedPaths(pcontext);
        if (ConsoleImage* pci = GetWindow()->GetConsoleImage())
            pci->RenderDropLine(pcontext);
        return;
    }

    // use flat shading
    pcontext->SetShadeMode(ShadeModeFlat);

    // draw the ships
    DrawShips(pcontext);
    DrawSelectedPaths(pcontext);

    // draw the grid
    pcontext->DrawLines(m_vertices, m_indices);

    DrawTop(pcontext);

    //Draw the drop line for the point in space (if there is one)
    {
        ConsoleImage*   pci = GetWindow()->GetConsoleImage();
        if (pci)
            pci->RenderDropLine(pcontext);
    }

}
 
void CommandGeo::SetCluster(IclusterIGC* pcluster)
{
    m_pcluster = pcluster;
}

const Color CommandGeo::s_colorGrid(0,0,64.0f/255.0f);
const Color CommandGeo::s_colorGridMajor(0,0,128.0f/255.0f);
const Color CommandGeo::s_colorDropLineUp(200.0f / 255.0f, 180.0f / 255.0f, 20.0f / 255.0f);
const Color CommandGeo::s_colorDropLineDown(150.0f / 255.0f, 100.0f / 255.0f, 0.0f / 255.0f);
const Color CommandGeo::s_colorFeet(0,0,128.0f/255.0f);
const Color CommandGeo::s_colorNeutral(1.0f, 1.0f, 1.0f);

const Color g_colorUp(75 / 255.0f, 124 / 255.0f, 88 / 255.0f);
const Color g_colorDown(2 / 255.0f, 84 / 255.0f, 84 / 255.0f);


//////////////////////////////////////////////////////////////////////////////
//
// ImageStringPane
//
//////////////////////////////////////////////////////////////////////////////

ImageStringPane::ImageStringPane(LPCSTR szText, LPCSTR szImage, bool bUp, int Layout)
{
    m_pStringPane = new StringPane(szText, TrekResources::SmallFont());
    m_pStringPane->SetTextColor(bUp ? g_colorUp : g_colorDown);

    TRef<SurfacePane> pSurfacePane;

    if (szImage)
        pSurfacePane = new SurfacePane(GetModeler()->LoadSurface(szImage, true));

    TRef<RowPane> pRow = new RowPane();

    if (Layout == ImageLeft && szImage)
        pRow->InsertAtBottom(pSurfacePane);

    pRow->InsertAtBottom(m_pStringPane);

    if (Layout != ImageLeft && szImage)
        pRow->InsertAtBottom(pSurfacePane);
    
    TRef<BorderPane> pBorderPane = 
        new BorderPane(
            1, 
            bUp ? g_colorDown : g_colorUp,
            pRow
        );

    InsertAtBottom(pBorderPane);
}


void ImageStringPane::UpdateLayout()
{
    DefaultUpdateLayout();
}


void ImageStringPane::SetString(LPCSTR szText)
{
    m_pStringPane->SetString(szText);
}


//////////////////////////////////////////////////////////////////////////////
//
// ImageStringButtonPane
//
//////////////////////////////////////////////////////////////////////////////

ImageStringButtonPane::ImageStringButtonPane(LPCSTR szText, LPCSTR szImageUp, LPCSTR szImageDn, int Layout)
{

     m_pButtonPane =
        CreateTrekButton(
            new EdgePane(m_pImageStringPaneUp = new ImageStringPane(szText, szImageUp, true, Layout), true),
            new EdgePane(m_pImageStringPaneDn = new ImageStringPane(szText, szImageDn, false, Layout), false)
        );

    InsertAtBottom(m_pButtonPane);
}


void ImageStringButtonPane::UpdateLayout()
{
    DefaultUpdateLayout();
}


void ImageStringButtonPane::SetString(LPCSTR szText)
{
    m_pImageStringPaneUp->SetString(szText);
    m_pImageStringPaneDn->SetString(szText);
}

IEventSource* ImageStringButtonPane::GetEventSource()
{
    return m_pButtonPane->GetEventSource();
}
