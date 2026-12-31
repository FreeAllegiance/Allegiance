#include "pch.h"
#include "cmdview.h"

#include <button.h>
#include <controls.h>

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
    m_radius(radius)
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
                const Color& color = vecPosition.Z() > m_zGrid ? s_colorDropLineUp : s_colorDropLineDown;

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
    IwarpIGC* pwarpCommitted = pship->GetWaypointWarp();

    // Only meaningful for the ship itself (not a ripcord model), and only while it is
    // still in the cluster that warp leaves from - once through, the server picks again.
    bool bCommitted = (poriginModel == (ImodelIGC*)pship) &&
                      (pwarpCommitted != NULL) &&
                      (pwarpCommitted->GetCluster() == pclusterOrigin);

    // A ship the client only knows from its PlayerInfo - one that has never been in our
    // sector - has no hull and so no hit test: GetPosition() would read through NULL.
    // We still know its sector (LastSeenSector) and, if it has committed to an aleph,
    // where it is heading, which is all the first hop needs. Without that there is no
    // honest place to search from, so draw nothing.
    Vector positionOrigin;
    if (poriginModel->GetThingSite() != NULL)
        positionOrigin = poriginModel->GetPosition();
    else if (bCommitted)
        positionOrigin = pwarpCommitted->GetPosition();
    else
        return NULL;

    if (!bCommitted)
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

    m_pathVertices.SetEmpty();
    m_pathIndices.SetEmpty();

    const DWORD dwNow = ::GetTickCount();
    const DWORD c_dwRouteCacheTTL = 250; // ms between route recomputations when inputs are unchanged

    while (pshipLink != NULL) {
        IshipIGC* pship = pshipLink->data();

        // The chat subjects keep a reference to a ship that is gone - a constructor that
        // has built its station, a drone that has died - until the console resets them.
        // A terminated ship has no position (its hit test is released), so skip it.
        // A ship we only know from its PlayerInfo has no hit test either (it gets no hull
        // until it turns up in our sector), but it can still be drawn from - BuildRoute
        // deals with that.
        if (pship->GetMission() == NULL)
        {
            pshipLink = pshipLink->next();
            continue;
        }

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

            // A target without a thing site has no position to draw to: a ship we have
            // never seen has no hit test (see BuildRoute).
            if (!ptarget || (ptarget->GetMission() == NULL) || (ptarget->GetThingSite() == NULL))
            {
                pshipLink = pshipLink->next();
                continue;
            }

            // Determine origin model based on ripcord state
            ImodelIGC* poriginModel = pship->fRipcordActive() ? pship->GetRipcordModel() : pship;
            assert(poriginModel);

            if (poriginModel->GetMission() == NULL)
            {
                pshipLink = pshipLink->next();
                continue;
            }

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
            else
            {
                // Off-sector cases (2-6): check cached route before running BuildRoute.
                IwarpIGC* pwarpWaypoint = pship->GetWaypointWarp();
                ShipID shipID = pship->GetObjectID();
                CachedPath* pcache = NULL;
                for (int iCache = 0; iCache < m_cachedPaths.GetCount(); iCache++)
                {
                    if (m_cachedPaths[iCache].shipID == shipID)
                    {
                        pcache = &m_cachedPaths[iCache];
                        break;
                    }
                }

                bool bCacheHit = pcache &&
                                 (pcache->pclusterOrigin == poriginModelCluster) &&
                                 (pcache->poriginModel == poriginModel) &&
                                 (pcache->ptarget == ptarget) &&
                                 (pcache->pwarpWaypoint == pwarpWaypoint) &&
                                 (pcache->bCoward == bCoward) &&
                                 ((dwNow - pcache->dwTickUpdated) < c_dwRouteCacheTTL);

                if (bCacheHit)
                {
                    pmodelOrigin = pcache->pmodelOrigin;
                    pmodelDest = pcache->pmodelDest;
                }
                else
                {
                    if (bOriginModelInOurCluster && !bTargetInOurCluster)
                    {
                        // CASE 2: Origin model in our cluster, target not in our cluster.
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

                    CachedPath entry;
                    entry.shipID = shipID;
                    entry.pclusterOrigin = poriginModelCluster;
                    entry.poriginModel = poriginModel;
                    entry.ptarget = ptarget;
                    entry.pwarpWaypoint = pwarpWaypoint;
                    entry.bCoward = bCoward;
                    entry.pmodelOrigin = pmodelOrigin;
                    entry.pmodelDest = pmodelDest;
                    entry.dwTickUpdated = dwNow;

                    if (pcache)
                        *pcache = entry;
                    else
                        m_cachedPaths.PushEnd(entry);
                }
            }

            // ===== BATCH THE PATH =====
            // Both ends need a position. A ship we only know by its PlayerInfo can be
            // "in our cluster" by its last seen sector and still have no hit test.
            if (pmodelOrigin && pmodelDest && pmodelOrigin != pmodelDest &&
                pmodelOrigin->GetMission() && pmodelDest->GetMission() &&
                pmodelOrigin->GetThingSite() && pmodelDest->GetThingSite())
            {
                Vector vOriginPos = pmodelOrigin->GetPosition();
                Vector vDestPos = pmodelDest->GetPosition();
                Color lineColor = pside ? pside->GetColor() : Color::White();

                WORD baseIndex = (WORD)m_pathVertices.GetCount();
                m_pathVertices.PushEnd(VertexL(vOriginPos, lineColor));
                m_pathVertices.PushEnd(VertexL(vDestPos, lineColor));
                m_pathIndices.PushEnd(baseIndex);
                m_pathIndices.PushEnd((WORD)(baseIndex + 1));
            }
        }

        pshipLink = pshipLink->next();
    }

    if (m_pathIndices.GetCount() > 0)
    {
        pcontext->PushState();
        pcontext->SetBlendMode(BlendModeAdd);
        pcontext->SetLineWidth(2.0f, true);
        pcontext->DrawLines(m_pathVertices, m_pathIndices);
        pcontext->SetLineWidth(1.0f, true);
        pcontext->PopState();
    }
}

void CommandGeo::Render(Context* pcontext)
{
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
    if (m_pcluster != pcluster)
    {
        m_pcluster = pcluster;
        m_cachedPaths.SetEmpty();
    }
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
