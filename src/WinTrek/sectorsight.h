#ifndef _sectorsight_h_
#define _sectorsight_h_

#include <radarshape.h>
#include <scanshadow.h>
#include <scanzones.h>
#include <sectormarks.h>
#include <targetsignature.h>

//////////////////////////////////////////////////////////////////////////////
//
// What our team knows of the sector on the screen, in the command view and in
// the live hangar: marks where ships slipped out of sight, the space that our
// radar covers, and the line and the button for a sector without any. The rules
// are in src/Inc/sectormarks.h, src/Inc/radarshape.h and src/Inc/sectorlook.h.
// Local fog and scan zones also work with "Other sectors in F3" off.
//
//////////////////////////////////////////////////////////////////////////////

struct SceneMark
{
    ShipMark    mark;
    std::string strAge;
};

// The marks to draw now. Empty in the cockpit.
void GetSceneMarks(std::vector<SceneMark>& marks);

bool ShowsScanZones();
void ToggleScanZones();
bool ShowsScanShadows();
void ToggleScanShadows();

// The light on the ground and the optional radar bodies.
class SectorLight
{
private:
    std::vector<RadarEye>   m_eyes;
    std::vector<RadarEye>   m_groundEyes;
    std::vector<ScanRock>   m_scanRocks;
    bool                    m_bShadows = false;
    std::vector<ImodelIGC*> m_sources, m_groundSources;   // only to compare
    RadarBodies             m_bodies;
    std::vector<VertexL>    m_shapeVertices;
    std::vector<MeshIndex>  m_shapeIndices;
    Time                    m_timeBodies;
    bool                    m_bShapes = false;      // whether the bodies show, and not only the light
    TRef<Surface>           m_pfog;
    std::vector<VertexL>    m_vertices;
    std::vector<MeshIndex>  m_indices;
    Time                    m_timeRead = Time::Now();
    IclusterIGC*            m_pclusterRead = NULL;  // only to compare
    IsideIGC*               m_psideRead = NULL;
    bool                    m_bShares = false;
    float                   m_radius = 0.0f, m_zGround = 0.0f;
    bool                    m_bOriginalColors = false;

    void ReadEyes(IclusterIGC* pcluster);
    void Make(float radius, float zGround);
    void DrawShapes(Context* pcontext, Camera* pcamera, float zGround, bool bOther, Time now);
    void DrawMesh(Context* pcontext, int cVertices, int cIndices);
    void DrawMesh(Context* pcontext, int cVertices, int cIndices, std::vector<VertexL>& vertices, std::vector<MeshIndex>& indices, Surface* ptexture = NULL);

public:
    void Draw(Context* pcontext, IclusterIGC* pcluster, float radius, float zGround, Camera* pcamera);

    // Whether our radar reaches there, as it is drawn. True while the bodies don't show, as then nothing is darker than the rest.
    bool IsCovered(const Vector& position) const;
};

// Why the sector on the screen is dark, or empty
ZString GetSceneNoRadarLine();

// Whether nobody of our team was in this sector yet
bool HasQuestionMark(IclusterIGC* pcluster);

// The button: one line in our team's chat, from us
void AskForProbeInScene();
bool WasProbeAsked();       // just now, so the button says so and does nothing

#endif
