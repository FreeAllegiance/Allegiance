#include <emmintrin.h>
#include "context.h"

#include "BackendDX9.h"
#include "camera.h"
#include "enginep.h"
#include "D3DDevice9.h"
#include "DrawBatch.h"
#include "material.h"
#include "UIVertexDefn.h"
#include "VertexGenerator.h"

#include <algorithm>
#include <vector>
#include <mask.h>
#include <matrix.h>

//////////////////////////////////////////////////////////////////////////////
//
// Plane
//
//////////////////////////////////////////////////////////////////////////////

float Plane::Distance(const HVector& vec) const
{
    return
          vec.X() * m_hvec.X()
        + vec.Y() * m_hvec.Y()
        + vec.Z() * m_hvec.Z()
        + vec.W() * m_hvec.W();
}

float Plane::Intersect(const HVector& v0, const HVector& v1) const
{
    HVector  vd = v1 - v0;
    float     a = m_hvec * v0;
    float     b = m_hvec * vd;
    float alpha = -a / b;

    return bound(alpha, 0.0f, 1.0f);
}

//////////////////////////////////////////////////////////////////////////////
//
// Context
//
//////////////////////////////////////////////////////////////////////////////

void Context::DrawShape(const ShapeCorner* pfrom, int count, const Point& point)
{
    if (count == 0) {
        return;
    }
    std::vector<VertexL> vertices;
    std::vector<MeshIndex> indices;
    vertices.reserve(count);
    indices.reserve(count);
    for (int i = 0; i < count; ++i) {
        const D3DCOLOR color = pfrom[i].color;
        vertices.push_back(VertexL(Vector(point.X() + pfrom[i].x, point.Y() + pfrom[i].y, 0.0f), Color(
            ((color >> 16) & 0xff) / 255.0f, ((color >> 8) & 0xff) / 255.0f, (color & 0xff) / 255.0f, (color >> 24) / 255.0f)));
        indices.push_back((MeshIndex)i);
    }

    PushState();
    SetTexture(NULL);
    SetShadeMode(ShadeModeGouraud);
    SetBlendMode(BlendModeSourceAlpha);
    SetCullMode(CullModeNone);
    DrawTriangles(vertices.data(), count, indices.data(), count);
    PopState();
}

//////////////////////////////////////////////////////////////////////////////
//
// State
//
//////////////////////////////////////////////////////////////////////////////

class StateChangeBase {};
typedef TBitMask<StateChangeBase, DWORD> StateChange;

class StateChangeMatrix                : public StateChange { public: StateChangeMatrix               () : StateChange(0x000001) {} };
class StateChangePerspectiveMatrix     : public StateChange { public: StateChangePerspectiveMatrix    () : StateChange(0x000002) {} };
class StateChangeViewMatrix            : public StateChange { public: StateChangeViewMatrix           () : StateChange(0x200000) {} };
class StateChangeMaterial              : public StateChange { public: StateChangeMaterial             () : StateChange(0x000004) {} };
class StateChangeTexture               : public StateChange { public: StateChangeTexture              () : StateChange(0x000008) {} };
class StateChangeShadeMode             : public StateChange { public: StateChangeShadeMode            () : StateChange(0x000010) {} };
class StateChangeBlendMode             : public StateChange { public: StateChangeBlendMode            () : StateChange(0x000020) {} };
class StateChangeZTest                 : public StateChange { public: StateChangeZTest                () : StateChange(0x000040) {} };
class StateChangeZWrite                : public StateChange { public: StateChangeZWrite               () : StateChange(0x000080) {} };
class StateChangeLinearFilter          : public StateChange { public: StateChangeLinearFilter         () : StateChange(0x000100) {} };
class StateChangePerspectiveCorrection : public StateChange { public: StateChangePerspectiveCorrection() : StateChange(0x000200) {} };
class StateChangeDither                : public StateChange { public: StateChangeDither               () : StateChange(0x000400) {} };
class StateChangeWrapMode              : public StateChange { public: StateChangeWrapMode             () : StateChange(0x000800) {} };
class StateChangeCullMode              : public StateChange { public: StateChangeCullMode             () : StateChange(0x001000) {} };
class StateChangeClipRect              : public StateChange { public: StateChangeClipRect             () : StateChange(0x002000) {} };
class StateChangeClipPlanes            : public StateChange { public: StateChangeClipPlanes           () : StateChange(0x004000) {} };
class StateChangeColor                 : public StateChange { public: StateChangeColor                () : StateChange(0x008000) {} };
class StateChangeAmbientLevel          : public StateChange { public: StateChangeAmbientLevel         () : StateChange(0x010000) {} };
class StateChangeLineWidth             : public StateChange { public: StateChangeLineWidth            () : StateChange(0x020000) {} };
class StateChangeColorKey              : public StateChange { public: StateChangeColorKey             () : StateChange(0x040000) {} };
class StateChangeDeformation           : public StateChange { public: StateChangeDeformation          () : StateChange(0x080000) {} };
class StateChangeAll                   : public StateChange { public: StateChangeAll                  () : StateChange(0xffffff) {} };

const StateChange stCommon =
      StateChangeMatrix()
    | StateChangeMaterial()
    | StateChangeTexture();

const StateChange stUncommon = StateChangeAll().Clear(stCommon);

class State : public IObjectSingle {
public:
    TRef<State>       m_pnext;
    TRef<Material>    m_pmaterial;
    TRef<Surface>     m_psurfaceTexture;
    TRef<Deformation> m_pdeform;

    Matrix            m_mat;
	Matrix            m_matWorldTM;
    Matrix            m_matPerspective;
	Matrix            m_matView;
    Rect              m_rectClip;
    int               m_countClipPlanes;
    bool              m_bZTest;
    bool              m_bZWrite;
    bool              m_bDither;
    bool              m_bColorKey;
    bool              m_bLinearFilter;
    bool              m_bPerspectiveCorrection;
    ShadeMode         m_shadeMode;
    BlendMode         m_blendMode;
    WrapMode          m_wrapMode;
    CullMode          m_cullMode;
    Color             m_color;
    float             m_ambientLevel;
    float             m_lineWidth;

    StateChange       m_maskChanges;
    StateChange       m_maskOverride;

    State()
    {
    }

    State(State* pstate) :
        m_pnext(pstate),
        m_maskChanges(),
        m_maskOverride()
    {
    }
};

//////////////////////////////////////////////////////////////////////////////
//
// Drawing Context
//
//////////////////////////////////////////////////////////////////////////////

class ContextImpl : public PrivateContext {
private:
    //////////////////////////////////////////////////////////////////////////////
    //
    // types
    //
    //////////////////////////////////////////////////////////////////////////////

    class WhiteSurfaceSite : public SurfaceSite {
    public:
        void UpdateSurface(Surface* psurface) 
        {
            psurface->FillSurface(Color::White());
        }
    };

    //////////////////////////////////////////////////////////////////////////////
    //
    // members
    //
    //////////////////////////////////////////////////////////////////////////////

    TRef<IDevice3D>          m_pdevice3D;
    TRef<State>              m_pstate;
    TRef<State>              m_pstateDevice;
    PrivateSurface*          m_psurface;

    //
    // Vertex buffers
    //

    Vertex*                  m_pvertexBuffer;
    int                      m_countVertexBuffer;

    MeshIndex*               m_pindexBuffer;
    int                      m_countIndexBuffer;

    //
    // What mode is the device in?
    //

    bool                     m_bRendering;
    bool                     m_bIn3DLayer;
    bool                     m_bInScene;
    bool                     m_bRenderingCallbacks;

    //
    // Culling
    //

    float                    m_focus;
    float                    m_near;
    float                    m_far;
    float                    m_aspect;
    float                    m_rxscale;
    float                    m_ryscale;
    float                    m_yscale;

    //
    // Level of detail
    //

    float                    m_lod;

    //////////////////////////////////////////////////////////////////////////////
    //
    // Decal Data
    //
    //////////////////////////////////////////////////////////////////////////////

    class Decal {
    public:
        Vector m_position;
        Color  m_color;
        float  m_scale;
        float  m_angle;
        Vector m_forward;
        Vector m_right;

        bool GetVertices(VertexL* pvertex) const
        {
            Vector v0;
            Vector v1;
            Vector v2;
            Vector v3;

            if (m_forward.IsZero()) {
                float c = cos(m_angle) * m_scale;
                float s = sin(m_angle) * m_scale;
                float dx = c - s;
                float dy = c + s;

                float x = m_position.X();
                float y = m_position.Y();
                float z = m_position.Z();

                v0 = Vector(x - dy, y + dx, z);
                v1 = Vector(x - dx, y - dy, z);
                v2 = Vector(x + dy, y - dx, z);
                v3 = Vector(x + dx, y + dy, z);
            } else {
                v0 = m_position - m_forward - m_right;
                v1 = m_position + m_forward - m_right;
                v2 = m_position + m_forward + m_right;
                v3 = m_position - m_forward + m_right;
            }

            float r = m_color.R();
            float g = m_color.G();
            float b = m_color.B();
            float a = m_color.A();

            pvertex[0] = VertexL(v0.X(), v0.Y(), v0.Z(), r, g, b, a, 0, 1);
            pvertex[1] = VertexL(v1.X(), v1.Y(), v1.Z(), r, g, b, a, 0, 0);
            pvertex[2] = VertexL(v2.X(), v2.Y(), v2.Z(), r, g, b, a, 1, 0);
            pvertex[3] = VertexL(v3.X(), v3.Y(), v3.Z(), r, g, b, a, 1, 1);

            return true;
        }
    };

    //////////////////////////////////////////////////////////////////////////////
    //
    // Decal Sets
    //
    //////////////////////////////////////////////////////////////////////////////

    class DecalSet {
    public:
        TRef<Surface>  m_psurface;
        TVector<Decal> m_vdecal;
    };

    TVector<DecalSet> m_vdecalSet;
    TVector<DecalSet> m_vdecalSetOpaque;

    //
    // Delayed 3D Rendering
    //

    class GeoCallbackData {
    public:
        TRef<IGeoCallback> m_pgeoCallback;
        Matrix             m_mat;
		Matrix			   m_matWorldTM;
        float              m_distance;
    };

    class CompareDistance {
    public:
        bool operator () (const GeoCallbackData& value1, const GeoCallbackData& value2)
        {
            return value1.m_distance < value2.m_distance;
        }
    };

    typedef TList<GeoCallbackData, DefaultNoEquals, CompareDistance> GeoCallbackDataList;

    GeoCallbackDataList m_listGeoCallbacks;
    GeoCallbackDataList m_listGeoCallbacksSorted;

    //
    // Counters
    //

    #ifdef EnablePerformanceCounters
        int m_countDrawString;
        int m_countDrawStringChars;
    #endif

     bool m_bYAxisInversion;
     IDrawListener* m_pdrawListener;

    //
    // 2D drawing that waits in the DrawBatch. The device stays behind, because drawing it at once would have changed settings. CatchUp()
    // makes them what they would have been.
    //

    enum { FilterAsIs, FilterNearest, FilterSmooth, FilterLetters };

    bool        m_bBehind = false;              // any of these
    StateChange m_maskBehind;                   // what UpdateState() would have set
    LeftBehind  m_behind;                       // its filter is one of the above
    bool        m_bCutOffBehind = false;
    bool        m_bInversionBehind = false;

    bool        m_bBatchStateGood = false;      // m_batchState is what m_pstateDevice and the cut-off are
    BatchState  m_batchState;                   // without a picture
    RECT        m_area = {};                    // where Direct3D draws

    //
    // A drawing that is being kept: see Image::RenderKept
    //

    TRef<KeptDrawing>   m_pkeeping;             // null if there is none
    LeftBehind          m_behindBefore;         // when it started
    uint32_t            m_cDrawsBefore = 0;
    uint32_t            m_cPartsBefore = 0;
    uint32_t            m_cCornersBefore = 0;
    bool        m_bBatchEmpty = false;          // all of it is cut off

public:
    //////////////////////////////////////////////////////////////////////////////
    //
    // Constructor
    //
    //////////////////////////////////////////////////////////////////////////////

	ContextImpl( PrivateSurface* psurface ) :
        #ifdef EnablePerformanceCounters
            m_countDrawString(0),
            m_countDrawStringChars(0),
        #endif
        m_pvertexBuffer(NULL),
        m_countVertexBuffer(0),
        m_pindexBuffer(NULL),
        m_countIndexBuffer(0),
        m_psurface( psurface ),
        m_bRendering(false),
        m_bIn3DLayer(false),
        m_bInScene(false),
        m_bRenderingCallbacks(false),
        m_bYAxisInversion(true),
        m_pdrawListener(NULL)
    {

		// Create a rasterizer and a 3D device
		TRef<Rasterizer> pRasterizer = CreateD3D9Rasterizer(psurface);
		if( pRasterizer == NULL )
		{
			return;
		}
		m_pdevice3D = CreateDevice3D( pRasterizer );

        // Setup the initial state
        m_pstateDevice = new State();

        m_pstateDevice->m_mat.SetIdentity();
		m_pstateDevice->m_matWorldTM.SetIdentity();
        m_pstateDevice->m_matPerspective.SetIdentity();
		m_pstateDevice->m_matView.SetIdentity();
        m_pstateDevice->m_pmaterial              = NULL;
        m_pstateDevice->m_bZTest                 = false;
        m_pstateDevice->m_bZWrite                = false;
        m_pstateDevice->m_bPerspectiveCorrection = false;
        m_pstateDevice->m_bDither                = false; //true;
        m_pstateDevice->m_bColorKey              = true;
        m_pstateDevice->m_bLinearFilter          = true;
        m_pstateDevice->m_shadeMode              = ShadeModeGouraud;
        m_pstateDevice->m_blendMode              = BlendModeSourceAlpha;
        m_pstateDevice->m_wrapMode               = WrapModeNone;
        m_pstateDevice->m_cullMode               = CullModeCCW;
        m_pstateDevice->m_maskChanges            = StateChangeAll();
        m_pstateDevice->m_maskOverride           = StateChange();
        m_pstateDevice->m_countClipPlanes        = 0;
        m_pstateDevice->m_rectClip               = 
            Rect(
                Point(0, 0),
                Point::Cast(m_psurface->GetSize())
            );
        m_pstateDevice->m_color                  = Color::White();
        m_pstateDevice->m_lineWidth              = 1;

		// Mirror default states with d3d9.
		CD3DDevice9::Get()->SetRenderState( D3DRS_ZENABLE, FALSE );
		CD3DDevice9::Get()->SetRenderState( D3DRS_ZWRITEENABLE, FALSE );
		CD3DDevice9::Get()->SetRenderState( D3DRS_SHADEMODE, D3DSHADE_GOURAUD );
		CD3DDevice9::Get()->SetRenderState( D3DRS_CULLMODE, D3DCULL_CCW );
		CD3DDevice9::Get()->SetRenderState( D3DRS_WRAP0, 0 );
		CD3DDevice9::Get()->SetRenderState( D3DRS_ALPHABLENDENABLE, false );
    }

    bool IsValid()
    {
        return m_pdevice3D != NULL && m_pdevice3D->IsValid();
    }

    void SetYAxisInversion(bool bValue) {
        if (m_bYAxisInversion == bValue) {
            return;
        }
        if (m_maskBehind.Test(StateChangeClipRect())) {
            CatchUp();      // the drawing area is the one from before
        }
        m_bYAxisInversion = bValue;
        m_bInversionBehind = true;
        m_bBehind = true;
        m_bBatchStateGood = false;
    }

    bool GetYAxisInversion() {
        return m_bYAxisInversion;
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Destructor
    //
    //////////////////////////////////////////////////////////////////////////////

    ~ContextImpl()
    {
        if (m_pvertexBuffer) {
            free(m_pvertexBuffer);
        }

        if (m_pindexBuffer) {
            free(m_pindexBuffer);
        }
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Capabilities
    //
    //////////////////////////////////////////////////////////////////////////////

    bool Has3DAcceleration()
    {
        return m_pdevice3D->Has3DAcceleration();
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Rendering Initialization
    //
    //////////////////////////////////////////////////////////////////////////////

    void BeginRendering()
    {
        ZAssert(!m_bRendering);
        ZAssert(!m_bInScene);
        ZAssert(!m_bIn3DLayer);

        m_bRendering = true;

        PushState();
        ForceState();
    }

    void EndRendering()
    {
        ZAssert(m_bRendering);

        PopState();

        if (m_bIn3DLayer) {
            End3DLayer();
        }
        CatchUp();
        EndScene();
        DrawBatch::Finish();

        m_bRendering = false;
    }

    PrivateSurface* GetSurface()
    {
        return m_psurface;
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Attributes
    //
    //////////////////////////////////////////////////////////////////////////////

    bool GetClipping()
    {
        return m_pdevice3D->GetClipping();
    }

    void SetClipping(bool bClip)
    {
        m_pdevice3D->SetClipping(bClip);
    }

    bool IsCulled(
        const Vector& vecOrigin,
              float   radius,
              bool&   bNotClipped
    ) {
        //  , this code assumes there are no non-uniform scales
        //     actualy it doesn't handle scales at all since radius isn't
        //     scaled.

        Vector vecEye = TransformLocalToEye(vecOrigin);

        float x      =  vecEye.X();
        float y      =  vecEye.Y();
        float z      =  vecEye.Z();
        float back   =  z - m_far;
        float front  =  m_near - z;
        float rx;
        float ry;
        float left;
        float right;
        float bottom;
        float top;

        if (m_focus == 0) {
            rx     = radius;
            ry     = radius;
            left   =  x - 1;
            right  = -x - 1;
            bottom =  y - 1;
            top    = -y - 1;
        } else {
            rx     = radius * m_rxscale;
            ry     = radius * m_ryscale;
            left   =  m_focus * x - z;
            right  = -m_focus * x - z;
            bottom =  m_yscale * y - z;
            top    = -m_yscale * y - z;
        }

        //
        // Is the sphere completely outside the frustum?
        //

        if (
               left   < -rx
            || right  < -rx
            || bottom < -ry
            || top    < -ry
            || back   < -radius
            || front  < -radius
        ) {
            bNotClipped = false;
            return true;
        }

        //
        // Is the sphere completely inside the frustum?
        //

        if (
               left   > rx
            && right  > rx
            && bottom > ry
            && top    > ry
            && back   > radius
            && front  > radius
        ) {
            bNotClipped = true;
            return false;
        }

        //
        // The sphere intersects the frustum's boundary.
        //

        bNotClipped = false;
        return false;
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // 2D Image Rendering
    //
    //////////////////////////////////////////////////////////////////////////////

    void DrawImage(
        Surface* psurface,
        const Rect& rectSource,
        bool bCentered,
        const Point& point
    ) {
        // !!! should really look at the device mode and the current transform
        // !!! this uses upper left as (0, 0) on psurface and DrawImage3D() uses lower left as (0, 0)
        // !!! this doesn't scale or rotate the image

        ZAssert(!m_bIn3DLayer);
        ZAssert(m_pstateDevice->m_matPerspective.GetType() < TransformRotate);
		PrivateSurface * pprivateSurfSource;
		CastTo( pprivateSurfSource, psurface );

		if( pprivateSurfSource->GetSurfaceType().Test(SurfaceTypeDummy() ) == true )
		{
			return;
		}

        DD2D();

        Point pointImage;
        if (TransformLocalToImage(Vector(point.X(), point.Y(), 0), pointImage)) {
            WinPoint pointScreen = TransformImageToSurface(pointImage);

            if (bCentered) {
                pointScreen.SetX(pointScreen.X() - (int)(rectSource.XSize() / 2.0f));
                pointScreen.SetY(pointScreen.Y() - (int)(rectSource.YSize() / 2.0f));
            } else {
                pointScreen.SetY(pointScreen.Y() - (int)rectSource.YSize());
            }

            m_psurface->BitBlt(
                pointScreen, 
                psurface, 
                WinRect::Cast(rectSource)
            );
        }
    }

    void DrawImage(
        Surface* psurface,
        bool bCentered,
        const Point& point
    ) {
		if( psurface != NULL )
		{
/*			if ( m_psurface->GetSize() == WinPoint( 800,500 ) )
			{
				DrawImage(
					psurface, 
    				WinRect(
        				WinPoint(0, 0),
        				WinPoint( 700, 400 )
        			), 
        			bCentered, 
        			point
        		);
			}
			else*/
			{
				DrawImage(
					psurface, 
    				WinRect(
        				WinPoint(0, 0),
        				psurface->GetSize()
        			), 
        			bCentered, 
        			point
        		);
			}
        }
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // 2D drawing that waits in the DrawBatch
    //
    //////////////////////////////////////////////////////////////////////////////

    bool CanBatch()
    {
        return DrawBatch::IsOn()
            && !m_bIn3DLayer
            && (m_pstateDevice->m_shadeMode == ShadeModeGouraud || m_pstateDevice->m_shadeMode == ShadeModeFlat)
            && m_pstateDevice->m_countClipPlanes == 0;
    }

    // Whether a point only moves, grows and turns on its way to the screen
    bool IsFlat()
    {
        const Matrix& mat = m_pstateDevice->m_matPerspective;
        return mat[3][0] == 0 && mat[3][1] == 0 && mat[3][3] == 1
            && m_pdevice3D->GetClipping()
            && m_pstateDevice->m_mat.GetType() == TransformIdentity
            && m_pstateDevice->m_matWorldTM.GetType() == TransformIdentity
            && m_pstateDevice->m_matView.GetType() == TransformIdentity;
    }

    // The drawing area as the rasterizer gives it to Direct3D. Only when the clip area changes: turning the picture over doesn't move it.
    void UpdateArea()
    {
        const Rect& clip = m_pstateDevice->m_rectClip;
        const float height = (float)m_psurface->GetSize().Y();
        const float yTop = m_bYAxisInversion ? height - clip.YMax() : clip.YMin();
        const float yBottom = m_bYAxisInversion ? height - clip.YMin() : clip.YMax();
        m_area.left = (int)clip.XMin();
        m_area.top = (int)yTop;
        m_area.right = m_area.left + (int)(clip.XMax() - clip.XMin());
        m_area.bottom = m_area.top + (int)(yBottom - yTop);
    }

    void UpdateBatchState()
    {
        if (m_bBatchStateGood && m_pstateDevice->m_maskChanges == StateChange()) {
            return;
        }
        if (m_pstateDevice->m_maskChanges.Test(StateChangeClipRect())) {
            UpdateArea();
        }

        const State& from = *m_pstateDevice;
        BatchState& state = m_batchState;
        memset(&state, 0, sizeof(state));
        state.texture = c_noTexture;
        state.blend = from.m_blendMode;
        state.wrap = WrapModeNone;
        state.filter = BatchFilter::Nearest;
        state.bDepthTest = from.m_bZTest ? 1 : 0;
        state.bDepthWrite = from.m_bZWrite ? 1 : 0;

        state.x = m_area.left;
        state.y = m_area.top;
        state.width = m_area.right - m_area.left;
        state.height = m_area.bottom - m_area.top;

        m_bBatchEmpty = state.width == 0 || state.height == 0;      // Direct3D doesn't cut at one that is inside out
        if (!m_scissors.empty()) {
            const RECT& cutOff = m_scissors.back();
            state.bCutOff = 1;
            state.left = cutOff.left;
            state.top = cutOff.top;
            state.right = cutOff.right;
            state.bottom = cutOff.bottom;
            m_bBatchEmpty = m_bBatchEmpty || cutOff.left >= cutOff.right || cutOff.top >= cutOff.bottom;
        }
        m_bBatchStateGood = true;
    }

    // What drawing at once would do with the settings of the device, for later. False if nothing of it would show.
    bool StartBatched()
    {
        UpdateBatchState();
        if (m_pstateDevice->m_maskChanges != StateChange()) {
            m_maskBehind.Set(m_pstateDevice->m_maskChanges);
            m_pstateDevice->m_maskChanges.Clear(StateChangeAll());
        }
        m_bBehind = true;
        if (m_bBatchEmpty) {
            return false;
        }
        DWORD bSmoothEdges = TRUE;
        CD3DDevice9::Get()->GetRenderState(D3DRS_MULTISAMPLEANTIALIAS, &bSmoothEdges);
        m_batchState.bSmoothEdges = (int32_t)bSmoothEdges;
        return true;
    }

    void CloseBatched(const BatchState& state, Surface* psurface, uint32_t count, const BatchBounds& bounds)
    {
        if (state.bCutOff && (bounds.xMax < state.left - 1 || bounds.xMin > state.right + 1
                           || bounds.yMax < state.top - 1 || bounds.yMin > state.bottom + 1)) {
            return;
        }
        DrawBatch::Get().Close(state, psurface, count, bounds);
    }

    void BatchQuad(const BatchState& state, Surface* psurface, const Color& color,
        float xmin, float xmax, float ymin, float ymax, float xtmin, float xtmax, float ytmin, float ytmax)
    {
        BatchCorner quad[4];
        SetQuad(quad, color, xmin, xmax, ymin, ymax, xtmin, xtmax, ytmin, ytmax);

        BatchBounds bounds = { quad[0].x, quad[0].y, quad[0].x, quad[0].y };
        for (int i = 1; i < 4; ++i) {
            const BatchBounds corner = { quad[i].x, quad[i].y, quad[i].x, quad[i].y };
            bounds.Add(corner);
        }

        // The same two triangles as in a strip
        BatchCorner* const pcorners = DrawBatch::Get().Open(6);
        pcorners[0] = quad[0];
        pcorners[1] = quad[1];
        pcorners[2] = quad[2];
        pcorners[3] = quad[1];
        pcorners[4] = quad[3];
        pcorners[5] = quad[2];
        CloseBatched(state, psurface, 6, bounds);
    }

    void BatchString(IEngineFont* pfont, const Color& color, const Point& point, const ZString& str)
    {
        BatchState state = m_batchState;
        Surface* const psurface = pfont->GetSurface();
        state.texture = psurface->GetTexHandle();
        state.wrap = m_pstateDevice->m_wrapMode;
        state.filter = BatchFilter::Letters;
        state.bSmoothEdges = FALSE;

        // Direct3D moved these corners to the screen by the drawing area, which is in whole pixels.
        const Matrix& mat = m_pstateDevice->m_matPerspective;
        const Rect& clip = m_pstateDevice->m_rectClip;
        if (clip.XSize() <= 0 || clip.YSize() <= 0) {
            return;
        }
        const float xScale = (float)state.width / clip.XSize();
        const float yScale = (float)state.height / clip.YSize();
        const float xOffset = (float)state.x - clip.XMin() * xScale;
        float toScreen[6] = {
            mat[0][0] * xScale, mat[0][1] * xScale, mat[0][3] * xScale + xOffset,
            mat[1][0] * yScale, mat[1][1] * yScale, mat[1][3] * yScale
        };
        if (m_bYAxisInversion) {
            toScreen[3] = -toScreen[3];
            toScreen[4] = -toScreen[4];
            toScreen[5] = (float)state.y + clip.YMax() * yScale - toScreen[5];
        } else {
            toScreen[5] += (float)state.y - clip.YMin() * yScale;
        }

        BatchCorner* const pcorners = DrawBatch::Get().Open(6 * str.GetLength());
        const int count = pfont->GetCorners(point, str, color, m_bYAxisInversion, toScreen, pcorners);
        if (count == 0) {
            return;
        }

        // From the first letter to the last, which are in a row
        BatchBounds bounds = { pcorners[0].x, pcorners[0].y, pcorners[0].x, pcorners[0].y };
        for (int i = 0; i < 12; ++i) {
            const BatchCorner& each = pcorners[i < 6 ? i : count - 12 + i];
            const BatchBounds corner = { each.x, each.y, each.x, each.y };
            bounds.Add(corner);
        }
        CloseBatched(state, psurface, count, bounds);
    }

    // The part of a shape that is in the clip area, into m_cutShape. A triangle that is cut goes through the same steps in the same order as
    // in ClipTriangles() of the 3D device, or the edges between two of them would come out another way.
    std::vector<BatchCorner> m_cutShape;            // at least as many as are in use

    struct CutCorner {
        float x, y;             // -1 to 1 across the clip area
        float color[4];
    };

    // How far inside one of the edges: 0 left, 1 right, 2 bottom, 3 top
    static float GetInside(const CutCorner& corner, int edge)
    {
        const float at = edge < 2 ? corner.x : corner.y;
        return edge % 2 ? 1 - at : 1 + at;
    }

    static CutCorner CutEdge(const CutCorner& from, const CutCorner& to, int edge)
    {
        const float way = edge < 2 ? to.x - from.x : to.y - from.y;
        const float part = bound(-GetInside(from, edge) / (edge % 2 ? -way : way), 0.0f, 1.0f);
        const float rest = 1 - part;
        CutCorner result;
        result.x = part * to.x + rest * from.x;
        result.y = part * to.y + rest * from.y;
        for (int i = 0; i < 4; ++i) {
            result.color[i] = part * to.color[i] + rest * from.color[i];
        }
        return result;
    }

    // Where a shape goes. First to -1 to 1 across the clip area with move, then to the screen
    struct ShapePlace {
        float xPoint, yPoint;
        float move[6];
        float xScale, yScale, xOffset, yOffset;
        float xMin, yMin, xMax, yMax;       // the clip area on the screen
    };

    static BatchCorner* AddCut(BatchCorner* pto, const CutCorner& from, const ShapePlace& place)
    {
        pto->x = bound(place.xScale * from.x + place.xOffset, place.xMin, place.xMax);
        pto->y = bound(place.yScale * from.y + place.yOffset, place.yMin, place.yMax);
        pto->z = 0.0f;
        pto->rhw = 1.0f;
        pto->color = MakeD3DCOLOR(Color(from.color[2], from.color[1], from.color[0], from.color[3]));
        pto->fU = 0.0f;
        pto->fV = 0.0f;
        return pto + 1;
    }

    static BatchCorner* AddCut(BatchCorner* pto, const CutCorner& a, const CutCorner& b, const CutCorner& c, const ShapePlace& place)
    {
        return AddCut(AddCut(AddCut(pto, a, place), b, place), c, place);
    }

    static const int c_cutCorners = 15;     // at most so many of a triangle: four cuts leave seven corners, which are five triangles

    // outside: of which edges each corner is, a bit for each. Returns the next free place
    static BatchCorner* CutTriangle(const ShapeCorner* pfrom, const float (&at)[3][2], const int (&outside)[3], const ShapePlace& place, BatchCorner* pto)
    {
        CutCorner corners[2][8];
        for (int j = 0; j < 3; ++j) {
            corners[0][j].x = at[j][0];
            corners[0][j].y = at[j][1];
            for (int k = 0; k < 4; ++k) {
                corners[0][j].color[k] = ((pfrom[j].color >> (8 * k)) & 0xff) / 255.0f;
            }
        }
        const CutCorner& a = corners[0][0];
        const CutCorner& b = corners[0][1];
        const CutCorner& c = corners[0][2];
        const int any = outside[0] | outside[1] | outside[2];

        if ((any & (any - 1)) == 0) {
            // Over one edge
            const int edge = any == 1 ? 0 : any == 2 ? 1 : any == 4 ? 2 : 3;
            if (outside[0]) {
                if (outside[1]) {
                    return AddCut(pto, CutEdge(c, a, edge), CutEdge(b, c, edge), c, place);
                }
                if (outside[2]) {
                    return AddCut(pto, CutEdge(a, b, edge), b, CutEdge(c, b, edge), place);
                }
                const CutCorner first = CutEdge(a, b, edge);
                pto = AddCut(pto, first, b, c, place);
                return AddCut(pto, first, c, CutEdge(a, c, edge), place);
            }
            if (outside[1]) {
                if (outside[2]) {
                    return AddCut(pto, a, CutEdge(a, b, edge), CutEdge(c, a, edge), place);
                }
                const CutCorner last = CutEdge(b, c, edge);
                pto = AddCut(pto, a, CutEdge(a, b, edge), last, place);
                return AddCut(pto, a, last, c, place);
            }
            const CutCorner last = CutEdge(b, c, edge);
            pto = AddCut(pto, a, b, last, place);
            return AddCut(pto, a, last, CutEdge(c, a, edge), place);
        }

        int cCorners = 3;
        int iNow = 0;
        for (int edge = 0; edge < 4 && cCorners > 0; ++edge) {
            if ((any & 1 << edge) == 0) {
                continue;
            }
            const CutCorner* const pin = corners[iNow];
            CutCorner* const pout = corners[1 - iNow];
            int cOut = 0;
            const CutCorner* pbefore = &pin[cCorners - 1];
            for (int j = 0; j < cCorners; ++j) {
                const bool bInside = GetInside(pin[j], edge) >= 0;
                if (bInside != (GetInside(*pbefore, edge) >= 0)) {
                    pout[cOut++] = CutEdge(*pbefore, pin[j], edge);
                }
                if (bInside) {
                    pout[cOut++] = pin[j];
                }
                pbefore = &pin[j];
            }
            cCorners = cOut;
            iNow = 1 - iNow;
        }
        for (int j = 1; j + 1 < cCorners; ++j) {
            pto = AddCut(pto, corners[iNow][0], corners[iNow][j], corners[iNow][j + 1], place);
        }
        return pto;
    }

    // pready: the corners as they are without the cut. Many marks are at the edge of the screen, and most of their triangles aren't cut,
    // so those only get copied. Returns how many corners there are in m_cutShape.
    uint32_t CutShape(const ShapeCorner* pfrom, const BatchCorner* pready, int count, const ShapePlace& place)
    {
        const size_t cRoom = (size_t)(count / 3) * c_cutCorners;
        if (m_cutShape.size() < cRoom) {
            m_cutShape.resize(cRoom);
        }
        BatchCorner* const pfirst = m_cutShape.data();
        BatchCorner* pto = pfirst;
        for (int i = 0; i + 2 < count; i += 3) {
            float at[3][2];
            int outside[3];
            for (int j = 0; j < 3; ++j) {
                const float xFrom = place.xPoint + pfrom[i + j].x;
                const float yFrom = place.yPoint + pfrom[i + j].y;
                const float x = place.move[0] * xFrom + place.move[1] * yFrom + place.move[2];
                const float y = place.move[3] * xFrom + place.move[4] * yFrom + place.move[5];
                at[j][0] = x;
                at[j][1] = y;
                outside[j] = (x < -1 ? 1 : 0) | (x > 1 ? 2 : 0) | (y < -1 ? 4 : 0) | (y > 1 ? 8 : 0);
            }
            if ((outside[0] | outside[1] | outside[2]) == 0) {
                memcpy(pto, pready + i, 3 * sizeof(BatchCorner));
                pto += 3;
            } else if ((outside[0] & outside[1] & outside[2]) == 0) {
                pto = CutTriangle(pfrom + i, at, outside, place, pto);
            }
        }
        return (uint32_t)(pto - pfirst);
    }

    // The way of a shape through the 3D device, without that
    void DrawShape(const ShapeCorner* pfrom, int count, const Point& point)
    {
        if (count == 0) {
            return;
        }

        // The 3D device draws upside down when the picture isn't turned over, and then has the edges of the clip area in the wrong places.
        const bool bBatch = CanBatch() && m_pstateDevice->m_rectClip.XSize() > 0 && m_pstateDevice->m_rectClip.YSize() > 0 && [this]() {
            UpdateBatchState();
            return m_area.top == (int)((float)m_psurface->GetSize().Y() - m_pstateDevice->m_rectClip.YMax());
        }();
        if (!bBatch || !IsFlat() || m_pstateDevice->m_pdeform != NULL
            || m_pstateDevice->m_maskOverride.Test(StateChangeTexture() | StateChangeShadeMode() | StateChangeBlendMode() | StateChangeCullMode())) {
            Context::DrawShape(pfrom, count, point);
            return;
        }

        BeginScene();

        if (StartBatched()) {
            BatchState state = m_batchState;
            state.blend = BlendModeSourceAlpha;

            // The same steps as in GetFullMatrix() and ConvertVertex() of the 3D device, so that every corner ends in the same place to the
            // last bit: first to -1 to 1 across the clip area, then to the screen.
            const Matrix& mat = m_pstateDevice->m_matPerspective;
            const Rect& clip = m_pstateDevice->m_rectClip;
            const Point center = clip.Center();
            const float yScreen = (float)m_psurface->GetSize().Y();
            ShapePlace place;
            place.xPoint = point.X();
            place.yPoint = point.Y();
            place.xScale = 0.5f * clip.XSize();
            place.yScale = -0.5f * clip.YSize();
            place.xOffset = center.X();
            place.yOffset = yScreen - center.Y();
            place.xMin = clip.XMin();
            place.yMin = yScreen - clip.YMax();
            place.xMax = clip.XMax();
            place.yMax = yScreen - clip.YMin();
            const float xIn = 1 / place.xScale;
            const float yIn = 1 / -place.yScale;
            place.move[0] = mat[0][0] * xIn;
            place.move[1] = mat[0][1] * xIn;
            place.move[2] = (mat[0][3] - center.X()) * xIn;
            place.move[3] = mat[1][0] * yIn;
            place.move[4] = mat[1][1] * yIn;
            place.move[5] = (mat[1][3] - center.Y()) * yIn;

            // Two at a time, x and y, because the marks have thousands of corners in each frame. As ConvertVertex: x and y are
            // move[0] * x + move[1] * y + move[2] and move[3] * x + move[4] * y + move[5], and then scale * x + offset, with 0 and 1 behind them.
            static_assert(sizeof(ShapeCorner) == 12 && sizeof(BatchCorner) == 28 && offsetof(BatchCorner, color) == 16, "x and y come first, then the color");
            const __m128 pointAll = _mm_setr_ps(place.xPoint, place.yPoint, 0, 0);
            const __m128 move = _mm_setr_ps(place.move[0], place.move[3], place.move[1], place.move[4]);
            const __m128 moveBy = _mm_setr_ps(place.move[2], place.move[5], 0, 0);
            const __m128 scale = _mm_setr_ps(place.xScale, place.yScale, 0, 0);
            const __m128 offset = _mm_setr_ps(place.xOffset, place.yOffset, 0, 1);
            __m128 least = _mm_set1_ps(FLT_MAX), most = _mm_set1_ps(-FLT_MAX);

            BatchCorner* const pcorners = DrawBatch::Get().Open(count);
            BatchCorner* pto = pcorners;
            for (const ShapeCorner *p = pfrom, *pend = pfrom + count; p != pend; ++p, ++pto) {
                const __m128 from = _mm_add_ps(pointAll, _mm_castpd_ps(_mm_load_sd((const double*)&p->x)));
                const __m128 parts = _mm_mul_ps(_mm_unpacklo_ps(from, from), move);
                const __m128 at = _mm_add_ps(_mm_add_ps(parts, _mm_movehl_ps(parts, parts)), moveBy);
                _mm_storeu_ps(&pto->x, _mm_add_ps(_mm_mul_ps(at, scale), offset));
                pto->color = p->color;
                pto->fU = 0.0f;
                pto->fV = 0.0f;
                least = _mm_min_ps(at, least);
                most = _mm_max_ps(at, most);
            }
            BatchBounds inside;
            _mm_storel_pi((__m64*)&inside.xMin, least);
            _mm_storel_pi((__m64*)&inside.xMax, most);

            if (inside.xMax >= -1 && inside.yMax >= -1 && inside.xMin <= 1 && inside.yMin <= 1) {
                uint32_t cReady = count;
                // Nothing can be drawn outside the whole surface, so there is nothing to cut off there. Many marks are at the screen's edge.
                const bool bWhole = clip.XMin() <= 0 && clip.YMin() <= 0 && clip.XMax() >= (float)m_psurface->GetSize().X() && clip.YMax() >= yScreen;
                if (!bWhole && (inside.xMin < -1 || inside.yMin < -1 || inside.xMax > 1 || inside.yMax > 1)) {
                    cReady = CutShape(pfrom, pcorners, count, place);
                    if (cReady > 0) {
                        memcpy(DrawBatch::Get().Open(cReady), m_cutShape.data(), cReady * sizeof(BatchCorner));
                    }
                    inside.xMin = (std::max)(inside.xMin, -1.0f);
                    inside.yMin = (std::max)(inside.yMin, -1.0f);
                    inside.xMax = (std::min)(inside.xMax, 1.0f);
                    inside.yMax = (std::min)(inside.yMax, 1.0f);
                }
                if (cReady > 0) {
                    const BatchBounds bounds = {
                        place.xScale * inside.xMin + place.xOffset, place.yScale * inside.yMax + place.yOffset,
                        place.xScale * inside.xMax + place.xOffset, place.yScale * inside.yMin + place.yOffset
                    };
                    CloseBatched(state, nullptr, cReady, bounds);
                }
            }
        }

        // PushState() to PopState() leave these to be set again.
        StateChange& maskChanges = m_pstateDevice->m_maskChanges;
        if (m_pstateDevice->m_psurfaceTexture != NULL) {
            maskChanges.Set(StateChangeTexture());
        }
        if (m_pstateDevice->m_shadeMode != ShadeModeGouraud) {
            maskChanges.Set(StateChangeShadeMode());
        }
        if (m_pstateDevice->m_blendMode != BlendModeSourceAlpha) {
            maskChanges.Set(StateChangeBlendMode());
        }
        if (m_pstateDevice->m_cullMode != CullModeNone) {
            maskChanges.Set(StateChangeCullMode());
        }
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Drawings that are kept
    //
    //////////////////////////////////////////////////////////////////////////////

    // All that what is drawn depends on, for pictures, areas, letters and shapes. False if they could come out in a way that isn't kept
    bool GetKeptState(KeptState& state)
    {
        if (!CanBatch() || !IsFlat() || !m_bInScene || m_pstateDevice->m_pdeform != NULL) {
            return false;
        }
        const State& from = *m_pstateDevice;
        const Rect& clip = from.m_rectClip;
        if (clip.XSize() < 1 || clip.YSize() < 1) {
            return false;
        }

        memset(&state, 0, sizeof(state));
        const Matrix& mat = from.m_matPerspective;
        state.matrix[0] = mat[0][0];
        state.matrix[1] = mat[0][1];
        state.matrix[2] = mat[0][3];
        state.matrix[3] = mat[1][0];
        state.matrix[4] = mat[1][1];
        state.matrix[5] = mat[1][3];
        state.clip[0] = clip.XMin();
        state.clip[1] = clip.YMin();
        state.clip[2] = clip.XMax();
        state.clip[3] = clip.YMax();
        const WinPoint& size = m_psurface->GetSize();
        state.width = size.X();
        state.height = size.Y();
        state.blend = from.m_blendMode;
        state.shade = from.m_shadeMode;
        state.wrap = from.m_wrapMode;
        state.bLinearFilter = from.m_bLinearFilter ? 1 : 0;
        state.bDepthTest = from.m_bZTest ? 1 : 0;
        state.bDepthWrite = from.m_bZWrite ? 1 : 0;
        state.bYAxisInversion = m_bYAxisInversion ? 1 : 0;
        static_assert(sizeof(state.locked) == sizeof(from.m_maskOverride), "a mask is one word");
        memcpy(&state.locked, &from.m_maskOverride, sizeof(state.locked));
        DWORD bSmoothEdges = TRUE;
        CD3DDevice9::Get()->GetRenderState(D3DRS_MULTISAMPLEANTIALIAS, &bSmoothEdges);
        state.bSmoothEdges = (int32_t)bSmoothEdges;
        if (!m_scissors.empty()) {
            const RECT& cutOff = m_scissors.back();
            state.bCutOff = 1;
            state.left = cutOff.left;
            state.top = cutOff.top;
            state.right = cutOff.right;
            state.bottom = cutOff.bottom;
        }
        return true;
    }

    // What is drawn from here on, after what was behind before
    void AddBehind(const LeftBehind& behind)
    {
        m_behind.bCull |= behind.bCull;
        if (behind.filter != FilterAsIs) {
            m_behind.filter = behind.filter;
        }
        m_behind.bLetterColors |= behind.bLetterColors;
        m_bBehind = true;
    }

    // Puts back what StartKeeping() set aside
    void StopKeeping()
    {
        m_pkeeping = NULL;
        const LeftBehind behind = m_behind;
        m_behind = m_behindBefore;
        AddBehind(behind);
    }

    void CannotKeep()
    {
        if (m_pkeeping != NULL) {
            StopKeeping();
        }
    }

    bool DrawKept(IObject* pdrawing)
    {
        const KeptDrawing& kept = *(KeptDrawing*)pdrawing;
        KeptState state;
        if (!GetKeptState(state) || memcmp(&state, &kept.state, sizeof(state)) != 0
            || (m_pdrawListener != NULL && !kept.bListened) || !kept.IsGood()) {
            return false;
        }

        if (m_pdrawListener != NULL) {
            for (const KeptDrawing::Event& each : kept.events) {
                if (each.kind == KeptDrawing::Event::String) {
                    m_pdrawListener->OnDrawString(each.rect, each.rectVisible, each.color, each.str);
                } else if (each.kind == KeptDrawing::Event::Image) {
                    m_pdrawListener->OnDrawImage(each.rect, each.rectVisible);
                } else {
                    m_pdrawListener->OnFillRect(each.rect, each.rectVisible, each.color);
                }
            }
            if (m_pkeeping != NULL) {
                m_pkeeping->events.insert(m_pkeeping->events.end(), kept.events.begin(), kept.events.end());
            }
        }

        kept.Draw(DrawBatch::Get());
        AddBehind(kept.behind);
        CD3DDevice9::Get()->SetRenderState(D3DRS_MULTISAMPLEANTIALIAS, kept.bSmoothEdgesAfter);
        return true;
    }

    bool StartKeeping()
    {
        if (m_pkeeping != NULL) {
            return false;
        }
        TRef<KeptDrawing> pdrawing = new KeptDrawing();
        if (!GetKeptState(pdrawing->state)) {
            return false;
        }
        pdrawing->bListened = m_pdrawListener != NULL;
        m_pkeeping = pdrawing;
        m_behindBefore = m_behind;
        m_behind = LeftBehind();
        const DrawBatch& batch = DrawBatch::Get();
        m_cDrawsBefore = batch.GetDrawCount();
        m_cPartsBefore = batch.GetPartCount();
        m_cCornersBefore = batch.GetCornerCount();
        return true;
    }

    bool FinishKeeping(TRef<IObject>& pdrawing)
    {
        pdrawing = NULL;
        const DrawBatch& batch = DrawBatch::Get();
        if (m_pkeeping == NULL || batch.GetDrawCount() != m_cDrawsBefore) {
            CannotKeep();       // something else used the device, or this was stopped
            return false;
        }
        TRef<KeptDrawing> pkept = m_pkeeping;
        pkept->Fill(batch, m_cPartsBefore, m_cCornersBefore);
        pkept->behind = m_behind;
        DWORD bSmoothEdges = TRUE;
        CD3DDevice9::Get()->GetRenderState(D3DRS_MULTISAMPLEANTIALIAS, &bSmoothEdges);
        pkept->bSmoothEdgesAfter = (int32_t)bSmoothEdges;
        StopKeeping();
        pdrawing = (IObject*)(KeptDrawing*)pkept;
        return true;
    }

    void Note(KeptDrawing::Event::Kind kind, const Rect& rect, const Rect& rectVisible, const Color& color, const ZString& str)
    {
        if (m_pkeeping != NULL) {
            m_pkeeping->events.push_back({ kind, rect, rectVisible, color, str });
        }
    }

    // Before anything uses the device or changes a setting of it, but for the ones that DrawBatch::Needs() knows of
    void CatchUp()
    {
        CannotKeep();
        if (!m_bBehind) {
            return;
        }
        m_bBehind = false;

        if (m_bInversionBehind) {
            m_bInversionBehind = false;
            m_pdevice3D->SetYAxisInversion(m_bYAxisInversion);
        }
        if (m_bCutOffBehind) {
            m_bCutOffBehind = false;
            ApplyScissor();
        }
        if (m_maskBehind != StateChange()) {
            const StateChange maskBehind = m_maskBehind;
            m_maskBehind.Clear(StateChangeAll());
            SetDeviceStates(maskBehind);
        }

        CD3DDevice9* const pDev = CD3DDevice9::Get();
        if (m_behind.bCull) {
            m_behind.bCull = false;
            pDev->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
        }
        if (m_behind.filter == FilterLetters) {
            pDev->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
            pDev->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_POINT);
        } else if (m_behind.filter != FilterAsIs) {
            const DWORD filter = m_behind.filter == FilterSmooth ? D3DTEXF_LINEAR : D3DTEXF_POINT;
            pDev->SetSamplerState(0, D3DSAMP_MAGFILTER, filter);
            pDev->SetSamplerState(0, D3DSAMP_MINFILTER, filter);
            pDev->SetSamplerState(0, D3DSAMP_MIPFILTER, filter);
        }
        m_behind.filter = FilterAsIs;
        if (m_behind.bLetterColors) {
            m_behind.bLetterColors = false;
            pDev->SetRenderState(D3DRS_COLORVERTEX, TRUE);
            pDev->SetRenderState(D3DRS_DIFFUSEMATERIALSOURCE, D3DMCS_COLOR1);
        }
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // 3D Image Rendering
    //
    //////////////////////////////////////////////////////////////////////////////

    void SetDrawListener(IDrawListener* plistener)
    {
        CannotKeep();
        m_pdrawListener = plistener;
    }

    // Where GetQuadHandle() puts a rectangle on the surface
    Rect GetSurfaceRect(const Rect& rect)
    {
        const Matrix& mat = m_pstateDevice->m_matPerspective;
        Rect result;
        for (int i = 0; i < 4; ++i) {
            float x = (i & 1) ? rect.XMax() : rect.XMin();
            float y = (i & 2) ? rect.YMax() : rect.YMin();
            Point point(
                x * mat[0][0] + y * mat[0][1] + mat[0][3],
                x * mat[1][0] + y * mat[1][1] + mat[1][3]
            );
            if (m_bYAxisInversion) {
                point.SetY((float)m_psurface->GetSize().Y() - point.Y());
            }
            if (i == 0) {
                result = Rect(point, point);
            } else {
                result.Accumulate(Rect(point, point));
            }
        }
        return result;
    }

    Rect GetVisibleRect(const Rect& rectSurface)
    {
        Rect result = rectSurface;
        result.Intersect(Rect(Point(0, 0), Point::Cast(m_psurface->GetSize())));
        if (!m_scissors.empty()) {
            result.Intersect(Rect(m_scissors.back()));
        }
        return result;
    }

    void DrawImage3D(
              Surface* psurface,
        const Rect&    rectSource,
        const Color&   color,
              bool     bCentered,
        const Point&   point
    ) {
        ZAssert(m_bRendering);

        if (!m_bInScene) {
            Texture2D();
        }

        Point sizeSource(Point::Cast(psurface->GetSize()));

        float xOffset = point.X() - (bCentered ? rectSource.XSize() / 2 : 0);
        float yOffset = point.Y() - (bCentered ? rectSource.YSize() / 2 : 0);

        float xmin = xOffset;
        float xmax = xOffset + rectSource.XSize();
        float ymin = yOffset;
        float ymax = yOffset + rectSource.YSize();

        float xt;
        float yt;

        xt = 1.0f / sizeSource.X();
        yt = 1.0f / sizeSource.Y();

        float xtmin = xt * rectSource.XMin();
        float xtmax = xt * rectSource.XMax();

        float ytmin = yt * (sizeSource.Y() - rectSource.YMin());
        float ytmax = yt * (sizeSource.Y() - rectSource.YMax());

        static MeshIndex indices[6] = { 0, 2, 1, 0, 3, 2 };

        if (m_pdrawListener) {
            Rect rectSurface = GetSurfaceRect(Rect(xmin, ymin, xmax, ymax));
            const Rect rectVisible = GetVisibleRect(rectSurface);
            m_pdrawListener->OnDrawImage(rectSurface, rectVisible);
            Note(KeptDrawing::Event::Image, rectSurface, rectVisible, color, ZString());
        }

        if (CanBatch()) {
            if (StartBatched()) {
                const bool bSmooth = GetLinearFilter();
                BatchState state = m_batchState;
                state.texture = psurface->GetTexHandle();
                state.wrap = m_pstateDevice->m_wrapMode;
                state.filter = bSmooth ? BatchFilter::Smooth : BatchFilter::Nearest;
                BatchQuad(state, psurface, color, xmin, xmax, ymin, ymax, xtmin, xtmax, ytmin, ytmax);
            }
            m_maskBehind.Set(StateChangeTexture());
            m_behind.bCull = true;
            m_behind.filter = GetLinearFilter() ? FilterSmooth : FilterNearest;
            return;
        }

        UpdateState();

		CD3DDevice9 * pDev = CD3DDevice9::Get();
		CVRAMManager::Get()->SetTexture( psurface->GetTexHandle(), 0 );


		switch (GetShadeMode()) 
		{
            case ShadeModeCopy:
                {
                    Vertex vertices[4] = {
                        Vertex(xmin, ymax, 0, 0, 0, 1, xtmin, ytmax),
                        Vertex(xmin, ymin, 0, 0, 0, 1, xtmin, ytmin),
                        Vertex(xmax, ymin, 0, 0, 0, 1, xtmax, ytmin),
                        Vertex(xmax, ymax, 0, 0, 0, 1, xtmax, ytmax)
                    };
//                    m_pdevice3D->DrawTriangles(vertices, 4, indices, 6);
                    ZAssert( false && "TBD" );
                }
                break;

            case ShadeModeFlat:
            case ShadeModeGouraud:
                {
                    CVBIBManager::SVBIBHandle * phVB = GetQuadHandle(color, xmin, xmax, ymin, ymax, xtmin, xtmax, ytmin, ytmax);
                    if (phVB == nullptr) {
                        break;
                    }

					pDev->SetSamplerState(0, D3DSAMP_MAGFILTER, GetLinearFilter() ? D3DTEXF_LINEAR : D3DTEXF_POINT);
					pDev->SetSamplerState(0, D3DSAMP_MINFILTER, GetLinearFilter() ? D3DTEXF_LINEAR : D3DTEXF_POINT);
					pDev->SetSamplerState(0, D3DSAMP_MIPFILTER, GetLinearFilter() ? D3DTEXF_LINEAR : D3DTEXF_POINT);

					pDev->SetRenderState( D3DRS_CULLMODE, D3DCULL_NONE );
                    m_pdevice3D->SetShadeMode(ShadeModeFlat);
					m_pdevice3D->DrawTriangles( D3DPT_TRIANGLESTRIP, 2, phVB );
                    m_pdevice3D->SetShadeMode(m_pstateDevice->m_shadeMode);
				}
                break;

            default:
                ZError("Invalid shade mode");
                break;
        }

        m_pdevice3D->SetTexture(m_pstateDevice->m_psurfaceTexture);
    }

    void DrawImage3D(
        Surface* psurface,
        const Color& color,
        bool bCentered,
        const Point& point
    ) {
        DrawImage3D(
            psurface, 
            Rect(
                Point(0, 0),
                Point::Cast(psurface->GetSize())
            ),
            color,
            bCentered, 
            point
        );
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Text Rendering
    //
    //////////////////////////////////////////////////////////////////////////////

    void DrawString(	IEngineFont*   pfont,
						const Color&   color,
						const Point&   point,
						const ZString& str ) 
	{
		if( str.GetLength() == 0 )
		{
			return;
		}

       #ifdef EnablePerformanceCounters
            m_countDrawString++;
            m_countDrawStringChars += str.GetLength();
        #endif

        if (m_pdrawListener) {
            Rect rectSurface = GetSurfaceRect(Rect(point, point + Point::Cast(pfont->GetTextExtent(str))));
            const Rect rectVisible = GetVisibleRect(rectSurface);
            m_pdrawListener->OnDrawString(rectSurface, rectVisible, color, str);
            Note(KeptDrawing::Event::String, rectSurface, rectVisible, color, str);
        }

        // Letters that are turned go one text at a time: the card moves their corners, and is too exact about it to do the same here.
        const Matrix& mat = m_pstateDevice->m_matPerspective;
        if (CanBatch() && !m_pstateDevice->m_bZTest && !m_pstateDevice->m_bZWrite && IsFlat() && mat[0][1] == 0 && mat[1][0] == 0) {
            if (StartBatched()) {
                BatchString(pfont, color, point, str);
            }
            m_behind.filter = FilterLetters;
            m_behind.bLetterColors = true;
            CD3DDevice9::Get()->SetRenderState(D3DRS_MULTISAMPLEANTIALIAS, TRUE);
            return;
        }

        UpdateState();

        pfont->DrawString(point, str, color, m_bYAxisInversion);
    }

    void DrawRectangle(const Rect& rect, const Color& color)
    {
        Texture2D();

        static MeshIndex indices[8] = { 0, 1, 1, 2, 2, 3, 3, 0 };

        float xmin = rect.XMin();
        float xmax = rect.XMax();
        float ymin = rect.YMin();
        float ymax = rect.YMax();
        float r    = color.R();
        float g    = color.G();
        float b    = color.B();
        float a    = color.A();

        VertexL vertices[4] = {
            VertexL(xmin, ymax, 0, r, g, b, a, 0, 0),
            VertexL(xmin, ymin, 0, r, g, b, a, 0, 0),
            VertexL(xmax, ymin, 0, r, g, b, a, 0, 0),
            VertexL(xmax, ymax, 0, r, g, b, a, 0, 0)
        };

        m_pdevice3D->DrawLines(vertices, 4, indices, 8);
    }

    void SetQuad(UIFONTVERTEX* pVertexData, const Color& color, float xmin, float xmax, float ymin, float ymax, float xtmin, float xtmax, float ytmin, float ytmax)
    {
        Matrix & matRef = m_pstateDevice->m_matPerspective;
        float yOffset = m_bYAxisInversion ? ((float)m_psurface->GetSize().Y()) : 0;
        float yMultiplier = m_bYAxisInversion ? -1 : 1;
        const uint32_t packed = D3DRGBA(color.R(), color.G(), color.B(), color.A());

        // Transform the vertex positions by the values in m_pstateDevice->m_matPerspective.
        // The y-value is inverted relative to the target surface.
        pVertexData[0].x = (xmin * matRef[0][0]) + (ymax * matRef[0][1]) + matRef[0][3];
        pVertexData[0].y = yOffset + yMultiplier * ((xmin * matRef[1][0]) +
            (ymax * matRef[1][1]) +
            matRef[1][3]);
        pVertexData[0].z = 0.0f;
        pVertexData[0].rhw = 1.0f;
        pVertexData[0].color = packed;
        pVertexData[0].fU = xtmin;
        pVertexData[0].fV = m_bYAxisInversion ? ytmax : ytmin;

        pVertexData[1].x = (xmax * matRef[0][0]) + (ymax * matRef[0][1]) + matRef[0][3];
        pVertexData[1].y = yOffset + yMultiplier * ((xmax * matRef[1][0]) +
            (ymax * matRef[1][1]) +
            matRef[1][3]);
        pVertexData[1].z = 0.0f;
        pVertexData[1].rhw = 1.0f;
        pVertexData[1].color = packed;
        pVertexData[1].fU = xtmax;
        pVertexData[1].fV = m_bYAxisInversion ? ytmax : ytmin;

        pVertexData[2].x = (xmin * matRef[0][0]) + (ymin * matRef[0][1]) + matRef[0][3];
        pVertexData[2].y = yOffset + yMultiplier * ((xmin * matRef[1][0]) +
            (ymin * matRef[1][1]) +
            matRef[1][3]);
        pVertexData[2].z = 0.0f;
        pVertexData[2].rhw = 1.0f;
        pVertexData[2].color = packed;
        pVertexData[2].fU = xtmin;
        pVertexData[2].fV = m_bYAxisInversion ? ytmin : ytmax;

        pVertexData[3].x = (xmax * matRef[0][0]) + (ymin * matRef[0][1]) + matRef[0][3];
        pVertexData[3].y = yOffset + yMultiplier * ((xmax * matRef[1][0]) +
            (ymin * matRef[1][1]) +
            matRef[1][3]);
        pVertexData[3].z = 0.0f;
        pVertexData[3].rhw = 1.0f;
        pVertexData[3].color = packed;
        pVertexData[3].fU = xtmax;
        pVertexData[3].fV = m_bYAxisInversion ? ytmin : ytmax;

        // Adjust x and y coordinates for correct texture lookup.
        pVertexData[0].x -= 0.5f;
        pVertexData[0].y -= 0.5f;
        pVertexData[1].x -= 0.5f;
        pVertexData[1].y -= 0.5f;
        pVertexData[2].x -= 0.5f;
        pVertexData[2].y -= 0.5f;
        pVertexData[3].x -= 0.5f;
        pVertexData[3].y -= 0.5f;
    }

    CVBIBManager::SVBIBHandle * GetQuadHandle(const Color& color, float xmin, float xmax, float ymin, float ymax, float xtmin, float xtmax, float ytmin, float ytmax) {
        // SetQuad reads what it wrote, and the buffer is only good for writing.
        UIFONTVERTEX quad[4];
        SetQuad(quad, color, xmin, xmax, ymin, ymax, xtmin, xtmax, ytmin, ytmax);

        void* pVertexData;
        CVBIBManager::SVBIBHandle* phVB;

        // New dynamic VB path.
        phVB = CVertexGenerator::Get()->GetPredefinedDynamicBuffer(CVertexGenerator::ePDBT_UIFontVB);

        if (CVBIBManager::Get()->LockDynamicVertexBuffer(phVB, 4, &pVertexData) == false)
        {
            // Failed to lock the vertex buffer.
            ZAssert(false);
            return nullptr;
        }

        memcpy(pVertexData, quad, sizeof(quad));

        // Finished, unlock the buffer, set the stream.
        CVBIBManager::Get()->UnlockDynamicVertexBuffer(phVB);

        return phVB;
    }

    void FillRect(const Rect& rect, const Color& color)
    {
        ZAssert(m_bRendering);

        if (!m_bInScene) {
            Texture2D();
        }

        float xOffset = 0;
        float yOffset = 0;

        float xmin = rect.XMin();
        float xmax = rect.XMax();
        float ymin = rect.YMin();
        float ymax = rect.YMax();

        static MeshIndex indices[6] = { 0, 2, 1, 0, 3, 2 };

        if (m_pdrawListener) {
            Rect rectSurface = GetSurfaceRect(rect);
            const Rect rectVisible = GetVisibleRect(rectSurface);
            m_pdrawListener->OnFillRect(rectSurface, rectVisible, color);
            Note(KeptDrawing::Event::Fill, rectSurface, rectVisible, color, ZString());
        }

        if (CanBatch()) {
            if (StartBatched()) {
                BatchQuad(m_batchState, nullptr, color, xmin, xmax, ymin, ymax, 0, 0, 1, 1);
            }
            m_maskBehind.Set(StateChangeTexture());
            m_behind.bCull = true;
            return;
        }

        UpdateState();

        CD3DDevice9 * pDev = CD3DDevice9::Get();
        CVRAMManager::Get()->SetTexture(INVALID_TEX_HANDLE, 0);

        // Grab the handle of the textured vertex dynamic VB.
        CVBIBManager::SVBIBHandle * phVB = GetQuadHandle(
            color,
            rect.XMin(),
            rect.XMax(),
            rect.YMin(),
            rect.YMax(),
            0,
            0,
            1,
            1
        );

        if (phVB == nullptr) {
            return;
        }

        pDev->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
        m_pdevice3D->SetShadeMode(ShadeModeFlat);
        m_pdevice3D->DrawTriangles(D3DPT_TRIANGLESTRIP, 2, phVB);
        m_pdevice3D->SetShadeMode(m_pstateDevice->m_shadeMode);

        //reset texture
        m_pdevice3D->SetTexture(m_pstateDevice->m_psurfaceTexture);
    }

    void FillInfinite(const Color& color)
    {
        DD2D();
        m_psurface->FillSurface(color);        
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // 3D Layers
    //
    //////////////////////////////////////////////////////////////////////////////

    void Begin3DLayer(Camera* pcamera, bool bZBuffer)
    {
        ZEnter("Context::Begin3DLayer");

        ZAssert(m_bRendering);
        ZAssert(!m_bIn3DLayer);

        //
        // Push the state so we can undo all the state changes
        //

        CatchUp();
        PushState();

		// Configure texture settings.
		CD3DDevice9 * pDev = CD3DDevice9::Get();
		CVRAMManager::Get()->SetTexture( INVALID_TEX_HANDLE, 0 );
		pDev->SetSamplerState( 0, D3DSAMP_MAGFILTER, pDev->GetMagFilter() );
		pDev->SetSamplerState( 0, D3DSAMP_MINFILTER, pDev->GetMinFilter() );
		pDev->SetSamplerState( 0, D3DSAMP_MIPFILTER, pDev->GetMipFilter() );
		if( pDev->IsAntiAliased() == true )
		{
			// Use this to view the difference between aa and non-aa.
			// Switches between the two every few frames.
/*			static int iCounter = 0;
			if( iCounter < 100 )
			{
				CD3DDevice9::SetRenderState( D3DRS_MULTISAMPLEANTIALIAS, TRUE );
			}
			else
			{
				CD3DDevice9::SetRenderState( D3DRS_MULTISAMPLEANTIALIAS, FALSE );
			}
			iCounter ++;
			if( iCounter >= 200 )
			{
				iCounter = 0;
			}*/

			// Switch AA on for the 3d layer.
			pDev->SetRenderState( D3DRS_MULTISAMPLEANTIALIAS, TRUE );
		}

		// Wacky scales in the world TM lead to wacky scales and normals.
		pDev->SetRenderState( D3DRS_NORMALIZENORMALS, TRUE );

        //
        // Integrate the 2D transforms up until this point with the 3D transform
        //

        pcamera->Update();

		// Store off a copy of the perspective matrix before the software clipping
		// settings have been applied.
        SetPerspectiveMatrix(pcamera->GetPerspectiveMatrix());

        //
        // Change this flag after we change the prespective matrix
        //

        m_bIn3DLayer = true;

        //
        // Apply the camera's transform
        //

		// D3D9 update. Separate out the view and world transform matrices.
        SetViewMatrix(pcamera->GetModelMatrix());
		SetTransform(pcamera->GetModelMatrix(), Matrix::GetIdentity());

        //
        // start the 3D Layer
        //

        BeginScene();

        //
        // Save some information needed for culling
        //

        WinPoint point = m_psurface->GetSize();

        m_focus   = pcamera->GetFocus();
        m_near    = pcamera->GetNear();
        m_far     = pcamera->GetFar();
        m_aspect  = float(point.Y()) / float(point.X());
        // a picture that is taller than the window shows more above and below, such as one that takes half of its width
        const Rect& clip = m_pstateDevice->m_rectClip;
        if (clip.XSize() > 0.0f && clip.YSize() > 0.0f) {
            m_aspect = std::max(m_aspect, clip.YSize() / clip.XSize());
        }
        m_yscale  = m_focus / m_aspect;
        m_rxscale = sqrt(m_focus * m_focus + 1.0f);
        m_ryscale = sqrt(m_yscale * m_yscale + 1.0f);

        //
        // Default to being frustum clipped
        //

        SetClipping(true);

        //
        // Initialize state
        //

        m_lod = FLT_MAX;

        //
        // Clear the ZBuffer
        //

        if (bZBuffer) {
            ZTrace("Clearing ZBuffer");
            UpdateState();
            m_pdevice3D->ClearZBuffer();

            SetZWrite(true, false);
            SetZTest(true, false);
        } else {
            //
            // turn off zbuffering for any future drawing
            //

            SetZWrite(false, false);
            SetZTest(false, false);
        }

        PushState();
    }

    void RenderCallbackGeos(GeoCallbackDataList& list)
    {
        GeoCallbackDataList::Iterator iter(list);

        while (!iter.End()) {
            GeoCallbackData& data = iter.Value();

            PushState();
			SetTransform(data.m_mat, data.m_matWorldTM);
            data.m_pgeoCallback->RenderCallback(this);
            PopState();

            iter.Next();
        }

        list.SetEmpty();
    }

    void End3DLayer()
    {
        ZExit("Context::Begin3DLayer");

        ZAssert(m_bRendering);
        ZAssert(m_bIn3DLayer);
        ZAssert(m_bInScene);

		//w0dka removed 7/8/09
		//CD3DDevice9::Get()->SetSamplerState( 0, D3DSAMP_MAGFILTER, D3DTEXF_POINT );
		//CD3DDevice9::Get()->SetSamplerState( 0, D3DSAMP_MINFILTER, D3DTEXF_POINT );

		if( CD3DDevice9::Get()->IsAntiAliased() == true )
		{
			CD3DDevice9::Get()->SetRenderState( D3DRS_ANTIALIASEDLINEENABLE, FALSE );
		}

        //
        // Restore the original state
        //

        PopState();

		//
        // Render any GeoCallbacks
        //

        m_bRenderingCallbacks = true;

        RenderCallbackGeos(m_listGeoCallbacksSorted);
        RenderCallbackGeos(m_listGeoCallbacks);

        m_bRenderingCallbacks = false;

        //
        // Draw decals
        //

        DrawCachedDecals();

        //
        // End the 3D layer
        //

        PopState();

        m_bIn3DLayer = false;
    }

    void BeginScene()
    {
        if (!m_bInScene) {
            CatchUp();
            m_pdevice3D->BeginScene();
            m_bInScene = true;
        }
    }

    void EndScene()
    {
        if (m_bInScene) {
            CatchUp();
            m_pdevice3D->EndScene();
            m_bInScene = false;
        }
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Level of detail
    //
    //////////////////////////////////////////////////////////////////////////////

    void SetLOD(float lod)
    {
        m_lod = lod;
    }

    float GetLOD()
    {
        return m_lod;
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Get State
    //
    //////////////////////////////////////////////////////////////////////////////

    const Color&         GetGlobalColor()           const { return m_pstateDevice->m_color                 ; }
    bool                 GetZTest()                 const { return m_pstateDevice->m_bZTest                ; }
    bool                 GetZWrite()                const { return m_pstateDevice->m_bZWrite               ; }
    bool                 GetPerspectiveCorrection() const { return m_pstateDevice->m_bPerspectiveCorrection; }
    bool                 GetDither()                const { return m_pstateDevice->m_bDither               ; }
    bool                 GetColorKey()              const { return m_pstateDevice->m_bColorKey             ; }
    bool                 GetLinearFilter()          const { return m_pstateDevice->m_bLinearFilter         ; }
    ShadeMode            GetShadeMode()             const { return m_pstateDevice->m_shadeMode             ; }
    BlendMode            GetBlendMode()             const { return m_pstateDevice->m_blendMode             ; }
    WrapMode             GetWrapMode()              const { return m_pstateDevice->m_wrapMode              ; }
    CullMode             GetCullMode()              const { return m_pstateDevice->m_cullMode              ; }
    Surface*             GetTexture()               const { return m_pstateDevice->m_psurfaceTexture       ; }
    Material*            GetMaterial()              const { return m_pstateDevice->m_pmaterial             ; }
    Deformation*         GetDeformation()           const { return m_pstateDevice->m_pdeform               ; }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Efficient State Changes
    //
    //////////////////////////////////////////////////////////////////////////////

    template<class ValueType>
    void DoSetState(
        const ValueType& value,
        ValueType& valueDevice,
        ValueType& valueState,
        bool bOverride,
        const StateChange& st
    ) {
        if (!m_pstateDevice->m_maskOverride.Test(st)) {
            if (value != valueDevice) {
                if (!m_pstate->m_maskChanges.Test(st)) {
                    valueState = valueDevice;
                    m_pstate->m_maskChanges.Set(st);
                }

                valueDevice = value;
                m_pstateDevice->m_maskChanges.Set(st);
            }

            if (bOverride) {
                m_pstate->m_maskOverride.Set(st);
                m_pstateDevice->m_maskOverride.Set(st);
            }
        }
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Efficient State Changes
    //
    //////////////////////////////////////////////////////////////////////////////

    void SetGlobalColor(const Color& color, bool bOverride)
    {
        DoSetState(
            color,
            m_pstateDevice->m_color,
            m_pstate->m_color,
            bOverride,
            StateChangeColor()
        );
    }

    void SetLinearFilter(bool b, bool bOverride)
    {
        DoSetState(
            b,
            m_pstateDevice->m_bLinearFilter,
            m_pstate->m_bLinearFilter,
            bOverride,
            StateChangeLinearFilter()
        );
    }

    void SetPerspectiveCorrection(bool b, bool bOverride)
    {
        DoSetState(
            b,
            m_pstateDevice->m_bPerspectiveCorrection,
            m_pstate->m_bPerspectiveCorrection,
            bOverride,
            StateChangePerspectiveCorrection()
        );
    }

    void SetDither(bool b, bool bOverride)
    {
        DoSetState(
            b,
            m_pstateDevice->m_bDither,
            m_pstate->m_bDither,
            bOverride,
            StateChangeDither()
        );
    }

    void SetColorKey(bool b, bool bOverride)
    {
        DoSetState(
            b,
            m_pstateDevice->m_bColorKey,
            m_pstate->m_bColorKey,
            bOverride,
            StateChangeColorKey()
        );
    }

    void SetZTest(bool b, bool bOverride)
    {
        DoSetState(
            b,
            m_pstateDevice->m_bZTest,
            m_pstate->m_bZTest,
            bOverride,
            StateChangeZTest()
        );
    }

    void SetZWrite(bool b, bool bOverride)
    {
        DoSetState(
            b,
            m_pstateDevice->m_bZWrite,
            m_pstate->m_bZWrite,
            bOverride,
            StateChangeZWrite()
        );
    }

    void SetShadeMode(ShadeMode shadeMode, bool bOverride)
    {
        DoSetState(
            shadeMode,
            m_pstateDevice->m_shadeMode,
            m_pstate->m_shadeMode,
            bOverride,
            StateChangeShadeMode()
        );
    }

    void SetBlendMode(BlendMode blendMode, bool bOverride)
    {
        DoSetState(
            blendMode,
            m_pstateDevice->m_blendMode,
            m_pstate->m_blendMode,
            bOverride,
            StateChangeBlendMode()
        );
    }

    void SetWrapMode(WrapMode wrapMode, bool bOverride)
    {
        DoSetState(
            wrapMode,
            m_pstateDevice->m_wrapMode,
            m_pstate->m_wrapMode,
            bOverride,
            StateChangeWrapMode()
        );
    }

    void SetCullMode(CullMode cullMode, bool bOverride)
    {
        DoSetState(
            cullMode,
            m_pstateDevice->m_cullMode,
            m_pstate->m_cullMode,
            bOverride,
            StateChangeCullMode()
        );
    }

    void SetMaterial(Material* pmaterial, bool bOverride)
    {
        DoSetState(
            TRef<Material>(pmaterial),
            m_pstateDevice->m_pmaterial,
            m_pstate->m_pmaterial,
            bOverride,
            StateChangeMaterial()
        );
    }

    void SetTexture(Surface* psurface, bool bOverride)
    {
        DoSetState(
            TRef<Surface>(psurface),
            m_pstateDevice->m_psurfaceTexture,
            m_pstate->m_psurfaceTexture,
            bOverride,
            StateChangeTexture()
        );
    }

    void SetDeformation(Deformation* pdeform, bool bOverride)
    {
        DoSetState(
            TRef<Deformation>(pdeform),
            m_pstateDevice->m_pdeform,
            m_pstate->m_pdeform,
            bOverride,
            StateChangeDeformation()
        );
    }

    void SetLineWidth(float width, bool bOverride = false)
    {
        DoSetState(
            width,
            m_pstateDevice->m_lineWidth,
            m_pstate->m_lineWidth,
            bOverride,
            StateChangeLineWidth()
        );
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Update the device states
    //
    //////////////////////////////////////////////////////////////////////////////

    void ForceState()
    {
        CatchUp();
        m_bBatchStateGood = false;
        UpdateArea();
        m_pdevice3D->SetYAxisInversion(m_bYAxisInversion);

        m_pdevice3D->SetMatrix(m_pstateDevice->m_mat, m_pstateDevice->m_matWorldTM);
        m_pdevice3D->SetMaterial(m_pstateDevice->m_pmaterial);
        m_pdevice3D->SetTexture(m_pstateDevice->m_psurfaceTexture);
        m_pdevice3D->SetDeformation(m_pstateDevice->m_pdeform);
        m_pdevice3D->SetPerspectiveMatrix(m_pstateDevice->m_matPerspective);
        m_pdevice3D->SetViewMatrix(m_pstateDevice->m_matView);
        m_pdevice3D->SetGlobalColor(m_pstateDevice->m_color);
        m_pdevice3D->SetClipRect(m_pstateDevice->m_rectClip);
        m_pdevice3D->SetShadeMode(m_pstateDevice->m_shadeMode);
        m_pdevice3D->SetBlendMode(m_pstateDevice->m_blendMode);
        m_pdevice3D->SetWrapMode(m_pstateDevice->m_wrapMode);
        m_pdevice3D->SetCullMode(m_pstateDevice->m_cullMode);
        m_pdevice3D->SetZTest(m_pstateDevice->m_bZTest);
        m_pdevice3D->SetZWrite(m_pstateDevice->m_bZWrite);
        m_pdevice3D->SetLinearFilter(m_pstateDevice->m_bLinearFilter);
        m_pdevice3D->SetPerspectiveCorrection(m_pstateDevice->m_bPerspectiveCorrection);
        m_pdevice3D->SetDither(m_pstateDevice->m_bDither);
        m_pdevice3D->SetColorKey(m_pstateDevice->m_bColorKey);
        m_pdevice3D->SetLineWidth(m_pstateDevice->m_lineWidth);

        m_pstateDevice->m_maskChanges.Clear(StateChangeAll());
    }

    void UpdateState()
    {
        CatchUp();
        const StateChange maskChanges = m_pstateDevice->m_maskChanges;
        m_pstateDevice->m_maskChanges.Clear(StateChangeAll());
        if (maskChanges != StateChange()) {
            m_bBatchStateGood = false;
            if (maskChanges.Test(StateChangeClipRect())) {
                UpdateArea();
            }
            SetDeviceStates(maskChanges);
        }
    }

    void SetDeviceStates(const StateChange& maskChanges)
    {
        if (maskChanges.Test(stCommon)) {
            if (maskChanges.Test(StateChangeMatrix())) {
				m_pdevice3D->SetMatrix(m_pstateDevice->m_mat, m_pstateDevice->m_matWorldTM);
            }

            if (maskChanges.Test(StateChangeMaterial())) {
                m_pdevice3D->SetMaterial(m_pstateDevice->m_pmaterial);
            }

            if (maskChanges.Test(StateChangeTexture())) {
                m_pdevice3D->SetTexture(m_pstateDevice->m_psurfaceTexture);
            }
        }

        if (maskChanges.Test(stUncommon)) {
            if (maskChanges.Test(StateChangeDeformation())) {
                m_pdevice3D->SetDeformation(m_pstateDevice->m_pdeform);
            }

            if (maskChanges.Test(StateChangePerspectiveMatrix())) {
                m_pdevice3D->SetPerspectiveMatrix(m_pstateDevice->m_matPerspective);
			}

			if( maskChanges.Test(StateChangeViewMatrix())) {
				m_pdevice3D->SetViewMatrix(m_pstateDevice->m_matView);
            }

            if (maskChanges.Test(StateChangeColor())) {
                m_pdevice3D->SetGlobalColor(m_pstateDevice->m_color);
            }

            if (maskChanges.Test(StateChangeClipRect())) {
                m_pdevice3D->SetClipRect(m_pstateDevice->m_rectClip);
            }

            if (maskChanges.Test(StateChangeShadeMode())) {
                m_pdevice3D->SetShadeMode(m_pstateDevice->m_shadeMode);
            }

            if (maskChanges.Test(StateChangeBlendMode())) {
                m_pdevice3D->SetBlendMode(m_pstateDevice->m_blendMode);
            }

            if (maskChanges.Test(StateChangeWrapMode())) {
                m_pdevice3D->SetWrapMode(m_pstateDevice->m_wrapMode);
            }

            if (maskChanges.Test(StateChangeCullMode())) {
                m_pdevice3D->SetCullMode(m_pstateDevice->m_cullMode);
            }

            if (maskChanges.Test(StateChangeZTest())) {
                m_pdevice3D->SetZTest(m_pstateDevice->m_bZTest);
            }

            if (maskChanges.Test(StateChangeZWrite())) {
                m_pdevice3D->SetZWrite(m_pstateDevice->m_bZWrite);
            }

            if (maskChanges.Test(StateChangeLinearFilter())) {
                m_pdevice3D->SetLinearFilter(m_pstateDevice->m_bLinearFilter);
            }

            if (maskChanges.Test(StateChangePerspectiveCorrection())) {
                m_pdevice3D->SetPerspectiveCorrection(m_pstateDevice->m_bPerspectiveCorrection);
            }

            if (maskChanges.Test(StateChangeDither())) {
                m_pdevice3D->SetDither(m_pstateDevice->m_bDither);
            }

            if (maskChanges.Test(StateChangeColorKey())) {
                m_pdevice3D->SetColorKey(m_pstateDevice->m_bColorKey);
            }

            if (maskChanges.Test(StateChangeLineWidth())) {
                m_pdevice3D->SetLineWidth(m_pstateDevice->m_lineWidth);
            }
        }
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Push and Pop
    //
    //////////////////////////////////////////////////////////////////////////////

    void PushState()
    {
        m_pstate = new State(m_pstate);
    }

    void PopState()
    {
        const StateChange& maskChanges = m_pstate->m_maskChanges;

        if (maskChanges.Test(stCommon)) {
            if (maskChanges.Test(StateChangeMatrix())) {
                m_pstateDevice->m_mat = m_pstate->m_mat;
				m_pstateDevice->m_matWorldTM = m_pstate->m_matWorldTM;
            }

            if (maskChanges.Test(StateChangeMaterial())) {
                m_pstateDevice->m_pmaterial = m_pstate->m_pmaterial;
            }

            if (maskChanges.Test(StateChangeTexture())) {
                m_pstateDevice->m_psurfaceTexture = m_pstate->m_psurfaceTexture;
            }
        }

        if (maskChanges.Test(stUncommon)) {
            if (maskChanges.Test(StateChangeDeformation())) {
                m_pstateDevice->m_pdeform = m_pstate->m_pdeform;
            }

            if (maskChanges.Test(StateChangeClipPlanes())) {
                while (m_pstateDevice->m_countClipPlanes > m_pstate->m_countClipPlanes) {
                    m_pdevice3D->RemoveClipPlane(0);
                    m_pstateDevice->m_countClipPlanes--;
                }
            }

            if (maskChanges.Test(StateChangeColor())) {
                m_pstateDevice->m_color = m_pstate->m_color;
            }

            if (maskChanges.Test(StateChangeClipRect())) {
                m_pstateDevice->m_rectClip = m_pstate->m_rectClip;
            }

            if (maskChanges.Test(StateChangePerspectiveMatrix())) {
                m_pstateDevice->m_matPerspective = m_pstate->m_matPerspective;
			}

			if (maskChanges.Test(StateChangeViewMatrix())) {
				m_pstateDevice->m_matView = m_pstate->m_matView;
            }

            if (maskChanges.Test(StateChangeShadeMode())) {
                m_pstateDevice->m_shadeMode = m_pstate->m_shadeMode;
            }

            if (maskChanges.Test(StateChangeBlendMode())) {
                m_pstateDevice->m_blendMode = m_pstate->m_blendMode;
            }

            if (maskChanges.Test(StateChangeWrapMode())) {
                m_pstateDevice->m_wrapMode = m_pstate->m_wrapMode;
            }

            if (maskChanges.Test(StateChangeCullMode())) {
                m_pstateDevice->m_cullMode = m_pstate->m_cullMode;
            }

            if (maskChanges.Test(StateChangeZTest())) {
                m_pstateDevice->m_bZTest = m_pstate->m_bZTest;
            }

            if (maskChanges.Test(StateChangeZWrite())) {
                m_pstateDevice->m_bZWrite = m_pstate->m_bZWrite;
            }

            if (maskChanges.Test(StateChangeLinearFilter())) {
                m_pstateDevice->m_bLinearFilter = m_pstate->m_bLinearFilter;
            }

            if (maskChanges.Test(StateChangePerspectiveCorrection())) {
                m_pstateDevice->m_bPerspectiveCorrection = m_pstate->m_bPerspectiveCorrection;
            }

            if (maskChanges.Test(StateChangeDither())) {
                m_pstateDevice->m_bDither = m_pstate->m_bDither;
            }

            if (maskChanges.Test(StateChangeColorKey())) {
                m_pstateDevice->m_bColorKey = m_pstate->m_bColorKey;
            }

            if (maskChanges.Test(StateChangeLineWidth())) {
                m_pstateDevice->m_lineWidth = m_pstate->m_lineWidth;
            }
        }

        m_pstateDevice->m_maskChanges.Set(m_pstate->m_maskChanges);
        m_pstateDevice->m_maskOverride.Clear(m_pstate->m_maskOverride);

        m_pstate = m_pstate->m_pnext;
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Clipping Rect
    //
    //////////////////////////////////////////////////////////////////////////////

    Point Transform2D(const Point& point)
    {
        Point pointImage;

        ZVerify(TransformLocalToImage(Vector(point.X(), point.Y(), 0), pointImage));

        return pointImage;
    }

    void Clip(const Rect& rect)
    {
        ZAssert(!m_bIn3DLayer);

        if (!m_pstate->m_maskChanges.Test(StateChangeClipRect())) {
            m_pstate->m_rectClip = m_pstateDevice->m_rectClip;
            m_pstate->m_maskChanges.Set(StateChangeClipRect());
        }

        m_pstateDevice->m_rectClip.Intersect(
            Rect(
                Transform2D(rect.Min()),
                Transform2D(rect.Max())
            )
        );

        m_pstateDevice->m_maskChanges.Set(StateChangeClipRect());
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Scissor
    //
    //////////////////////////////////////////////////////////////////////////////

    std::vector<RECT> m_scissors; // in surface pixels, the innermost last

    void ApplyScissor()
    {
        if (m_scissors.empty()) {
            BackendDX9::Get()->SetCutOff(nullptr);
        } else {
            const RECT& rect = m_scissors.back();
            const PixelRect area = { rect.left, rect.top, rect.right, rect.bottom };
            BackendDX9::Get()->SetCutOff(&area);
        }
    }

    void ScissorChanged()
    {
        m_bCutOffBehind = true;
        m_bBehind = true;
        m_bBatchStateGood = false;
    }

    void BeginScissor(const Rect& rect)
    {
        ZAssert(!m_bIn3DLayer);

        WinPoint pointMin = TransformImageToSurface(Transform2D(rect.Min()));
        WinPoint pointMax = TransformImageToSurface(Transform2D(rect.Max()));
        const WinPoint& size = m_psurface->GetSize();

        RECT area;
        area.left = (std::max)(0, (std::min)(pointMin.X(), pointMax.X()));
        area.top = (std::max)(0, (std::min)(pointMin.Y(), pointMax.Y()));
        area.right = (std::min)(size.X(), (std::max)(pointMin.X(), pointMax.X()));
        area.bottom = (std::min)(size.Y(), (std::max)(pointMin.Y(), pointMax.Y()));
        if (!m_scissors.empty()) {
            const RECT& outer = m_scissors.back();
            area.left = (std::max)(area.left, outer.left);
            area.top = (std::max)(area.top, outer.top);
            area.right = (std::min)(area.right, outer.right);
            area.bottom = (std::min)(area.bottom, outer.bottom);
        }
        area.right = (std::max)(area.right, area.left);
        area.bottom = (std::max)(area.bottom, area.top);

        m_scissors.push_back(area);
        ScissorChanged();
    }

    void EndScissor()
    {
        ZAssert(!m_scissors.empty());
        if (!m_scissors.empty()) {
            m_scissors.pop_back();
        }
        ScissorChanged();
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Clipping planes
    //
    //////////////////////////////////////////////////////////////////////////////

    void AddClipPlane(const Plane& plane)
    {
        if (!m_pstate->m_maskChanges.Test(StateChangeClipPlanes())) {
            m_pstate->m_countClipPlanes = m_pstateDevice->m_countClipPlanes;
            m_pstate->m_maskChanges.Set(StateChangeClipPlanes());
        }

        UpdateState();
        m_pdevice3D->AddClipPlane(plane);
        m_pstateDevice->m_countClipPlanes++;
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // 3D Modeling Transforms
    //
    //////////////////////////////////////////////////////////////////////////////

    void PreMatrixChanged()
    {
        ZAssert(m_bIn3DLayer);

        if (!m_pstate->m_maskChanges.Test(StateChangeMatrix())) {
            m_pstate->m_mat = m_pstateDevice->m_mat;
			m_pstate->m_matWorldTM = m_pstateDevice->m_matWorldTM;
            m_pstate->m_maskChanges.Set(StateChangeMatrix());
        }

        m_pstateDevice->m_maskChanges.Set(StateChangeMatrix());
    }

    void SetTransform(const Matrix& mat, const Matrix& worldTM)
    {
        PreMatrixChanged();
        m_pstateDevice->m_mat = mat;
		m_pstateDevice->m_matWorldTM = worldTM;
    }

	void SetPerspectiveMatrix( Camera * pcamera )
	{
        SetPerspectiveMatrix(pcamera->GetPerspectiveMatrix());
	}

	void SetViewMatrix( Camera * pcamera )
	{
		SetViewMatrix(pcamera->GetModelMatrix());
	}

    void Multiply(const Matrix& mat)
    {
        PreMatrixChanged();
        m_pstateDevice->m_mat.PreMultiply(mat);
        m_pstateDevice->m_matWorldTM.PreMultiply(mat);
    }

    void Rotate(const Vector& vec, float angle)
    {
        PreMatrixChanged();
        m_pstateDevice->m_mat.PreRotate(vec, angle);
        m_pstateDevice->m_matWorldTM.PreRotate(vec, angle);
    }

    void Translate(const Vector& vec)
    {
        PreMatrixChanged();
        m_pstateDevice->m_mat.PreTranslate(vec);
        m_pstateDevice->m_matWorldTM.PreTranslate(vec);
    }

    void Scale(const Vector& vec)
    {
        PreMatrixChanged();
        m_pstateDevice->m_mat.PreScale(vec);
        m_pstateDevice->m_matWorldTM.PreScale(vec);
    }

    void Scale3(float scale)
    {
        PreMatrixChanged();
        m_pstateDevice->m_mat.PreScale(scale);
        m_pstateDevice->m_matWorldTM.PreScale(scale);
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // 2D Modeling Transforms
    //
    //////////////////////////////////////////////////////////////////////////////

    void PrePerspectiveMatrixChanged()
    {
        ZAssert(!m_bIn3DLayer);

        if (!m_pstate->m_maskChanges.Test(StateChangePerspectiveMatrix())) {
            m_pstate->m_matPerspective = m_pstateDevice->m_matPerspective;
            m_pstate->m_maskChanges.Set(StateChangePerspectiveMatrix());
        }

        m_pstateDevice->m_maskChanges.Set(StateChangePerspectiveMatrix());
    }

    void SetMatrix(const Matrix2& mat)
    {
        PrePerspectiveMatrixChanged();
        m_pstateDevice->m_matPerspective = mat;
    }

    void Multiply(const Matrix2& mat)
    {
        PrePerspectiveMatrixChanged();
        m_pstateDevice->m_matPerspective.PreMultiply(mat);
    }

    void Rotate(float angle)
    {
        PrePerspectiveMatrixChanged();
        m_pstateDevice->m_matPerspective.PreRotate(Vector(0, 0, 1), angle);
    }

    void Translate(const Point& point)
    {
        PrePerspectiveMatrixChanged();
        m_pstateDevice->m_matPerspective.PreTranslate(Vector(point.X(), point.Y(), 0));
    }

    void Scale(const Point& point)
    {
        PrePerspectiveMatrixChanged();
        m_pstateDevice->m_matPerspective.PreScale(Vector(point.X(), point.Y(), 0));
    }

    void Scale2(float scale)
    {
        PrePerspectiveMatrixChanged();
        m_pstateDevice->m_matPerspective.PreScale(Vector(scale, scale, 1));
    }

    void SetPerspectiveMatrix(const Matrix& mat)
    {
        PrePerspectiveMatrixChanged();
        m_pstateDevice->m_matPerspective.PreMultiply(mat);
    }

    void SetViewMatrix(const Matrix& mat)
    {
        if (!m_pstate->m_maskChanges.Test(StateChangeViewMatrix())) {
            m_pstate->m_matView = m_pstateDevice->m_matView;
            m_pstate->m_maskChanges.Set(StateChangeViewMatrix());
        }
        m_pstateDevice->m_maskChanges.Set(StateChangeViewMatrix());
        m_pstateDevice->m_matView = mat;
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Transform Operations
    //
    //////////////////////////////////////////////////////////////////////////////

    const Matrix& GetLocalToEyeMatrix()
    {
        return m_pstateDevice->m_mat;
    }

    const Matrix& GetEyeToLocalMatrix()
    {
        UpdateState();
        return m_pdevice3D->GetInverseModelMatrix();
    }

    Vector TransformEyeToLocal(const Vector& vec)
    {
        return GetEyeToLocalMatrix().Transform(vec);
    }

    Vector TransformLocalToEye(const Vector& vec)
    {
        return GetLocalToEyeMatrix().Transform(vec);
    }

    Vector TransformDirectionToEye(const Vector& vec)
    {
        HVector hvec = m_pstateDevice->m_mat.Transform(HVector(vec.X(), vec.Y(), vec.Z(), 0));
        return Vector(hvec.X(), hvec.Y(), hvec.Z());
    }

    bool TransformEyeToImage(const Vector& vecEye, Point& point)
    {
        HVector hvecImage = m_pstateDevice->m_matPerspective.Transform(HVector(vecEye));

        if (hvecImage.W() < 0) {
            return false;
        }

        float rhw = 1.0f / hvecImage.W();
        point =
            Point(
                rhw * hvecImage.X(),
                rhw * hvecImage.Y()
            );

        return true;
    }

    bool TransformDirectionToImage(const Vector& vec, Point& point)
    {
        return TransformEyeToImage(TransformDirectionToEye(vec), point);
    }

    bool TransformLocalToImage(const Vector& vec, Point& point)
    {
        return TransformEyeToImage(TransformLocalToEye(vec), point);
    }

    WinPoint TransformImageToSurface(const Point& point)
    {
        const WinPoint& size = m_psurface->GetSize();
        int y = MakeInt(point.Y());

        return
            WinPoint(
                MakeInt(point.X()),
                m_bYAxisInversion ? (size.Y() - y) : y
            );
    }

    float GetImageRadius(const Vector& vec, float radius)
    {
        Vector vecEye = TransformLocalToEye(vec);

        Point point;
        if (TransformEyeToImage(vecEye, point)) {
            Point pointRadius;
            if (TransformEyeToImage(vecEye + Vector(radius, 0, 0), pointRadius)) {
                return pointRadius.X() - point.X();
            }
        }

        return radius;
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Lighting
    //
    //////////////////////////////////////////////////////////////////////////////

    void DirectionalLight(const Vector& vec, const Color& color)
    {
        UpdateState();
        m_pdevice3D->DirectionalLight(vec, color);
    }

    void BidirectionalLight(const Vector& direction, const Color& color, const Color& colorAlt)
    {
        UpdateState();
        m_pdevice3D->BidirectionalLight(direction, color, colorAlt);
    }

    void SetAmbientLevel(float ambientLevel)
    {
        //  , this should be on the state stack
        m_pdevice3D->SetAmbientLevel(ambientLevel);
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Callbacks
    //
    //////////////////////////////////////////////////////////////////////////////

    void DrawCallbackGeo(IGeoCallback* pgeoCallback, bool bSortObject)
    {
        if (m_bIn3DLayer) {
            if (m_bRenderingCallbacks) {
                PushState();
                pgeoCallback->RenderCallback(this);
                PopState();
            } else {
                if (bSortObject) {
                    GeoCallbackData dataNew;
                    dataNew.m_mat          = m_pstateDevice->m_mat;
					dataNew.m_matWorldTM   = m_pstateDevice->m_matWorldTM;
                    dataNew.m_pgeoCallback = pgeoCallback;
                    dataNew.m_distance     = m_pstateDevice->m_mat.GetTranslate().LengthSquared();

                    m_listGeoCallbacksSorted.InsertSorted(dataNew);
                } else {
                    m_listGeoCallbacks.PushFront();

                    GeoCallbackData& data = m_listGeoCallbacks.GetFront();
                    data.m_mat            = m_pstateDevice->m_mat;
					data.m_matWorldTM     = m_pstateDevice->m_matWorldTM;
                    data.m_pgeoCallback   = pgeoCallback;
                }
            }
        } else {
            //
            // Drawing a geo in 2D.  Draw it now even though it is a callback geo
            //

            pgeoCallback->RenderCallback(this);
        }
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Buffers
    //
    //////////////////////////////////////////////////////////////////////////////

    void SizeVertexBuffer(int count)
    {
        if (m_countVertexBuffer < count) {
            m_countVertexBuffer = count;
            m_pvertexBuffer = (Vertex*)realloc(m_pvertexBuffer, sizeof(Vertex) * count);
        }
    }

    void SizeIndexBuffer(int count)
    {
        if (m_countIndexBuffer < count) {
            m_countIndexBuffer = count;
            m_pindexBuffer = (MeshIndex*)realloc(m_pindexBuffer, sizeof(MeshIndex) * count);
        }
    }

    Vertex* GetVertexBuffer(int count)
    {
        SizeVertexBuffer(count);
        return m_pvertexBuffer;
    }

    MeshIndex* GetIndexBuffer(int count)
    {
        SizeIndexBuffer(count);
        return m_pindexBuffer;
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Buffers implemented by Device3D
    //
    //////////////////////////////////////////////////////////////////////////////

    VertexL* GetVertexLBuffer(int count)
    {
        return m_pdevice3D->GetVertexLBuffer(count);
    }

    VertexScreen* GetVertexScreenBuffer(int count)
    {
        return m_pdevice3D->GetVertexScreenBuffer(count);
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Context Drawing modes
    //
    //////////////////////////////////////////////////////////////////////////////

    void DD2D()
    {
        ZAssert(m_bRendering);
        ZAssert(!m_bIn3DLayer);

        EndScene();

        UpdateState();
    }

    void Texture2D()
    {
        ZAssert(m_bRendering);
        ZAssert(!m_bIn3DLayer);

        BeginScene();
        UpdateState();
    }

    void Mode3D()
    {
        ZAssert(m_bRendering);

        if (!m_bIn3DLayer) {
            Texture2D();
        } else {
            ZAssert(m_bInScene);
            UpdateState();
        }
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // External Rendering Calls
    //
    //////////////////////////////////////////////////////////////////////////////

    void DrawTriangles(const Vertex* pvertex, int vcount, const MeshIndex* pindex, int icount)
    {
        if (icount != 0) {
            Mode3D();
            m_pdevice3D->DrawTriangles(pvertex, vcount, pindex, icount);
        }
    }

    void DrawTriangles(const VertexL* pvertex, int vcount, const MeshIndex* pindex, int icount)
    {
        if (icount != 0) {
            Mode3D();
            m_pdevice3D->DrawTriangles(pvertex, vcount, pindex, icount);
        }
    }

    void DrawTriangles(const VertexScreen* pvertex, int vcount, const MeshIndex* pindex, int icount)
    {
        if (icount != 0) {
            Mode3D();
            m_pdevice3D->DrawTriangles(pvertex, vcount, pindex, icount);
        }
    }

    void DrawTriangles(const D3DVertex* pvertex, int vcount, const MeshIndex* pindex, int icount)
    {
        Mode3D();
        m_pdevice3D->DrawTriangles(pvertex, vcount, pindex, icount);
    }

    void DrawLineStrip(const Vertex* pvertex, int vcount)
    {
        int icount = (vcount - 1) * 2;
        MeshIndex* pindex = GetIndexBuffer(icount);

        for (int index = 0; index < vcount - 1; index++) {
            pindex[index * 2    ] = index;
            pindex[index * 2 + 1] = index + 1;
        }

        DrawLines(pvertex, vcount, pindex, icount);
    }

    void DrawLineStrip(const VertexL* pvertex, int vcount)
    {
        int icount = (vcount - 1) * 2;
        MeshIndex* pindex = GetIndexBuffer(icount);

        for (int index = 0; index < vcount - 1; index++) {
            pindex[index * 2    ] = index;
            pindex[index * 2 + 1] = index + 1;
        }

        DrawLines(pvertex, vcount, pindex, icount);
    }

    void DrawLineStrip(const VertexScreen* pvertex, int vcount)
    {
        int icount = (vcount - 1) * 2;
        MeshIndex* pindex = GetIndexBuffer(icount);

        for (int index = 0; index < vcount - 1; index++) {
            pindex[index * 2    ] = index;
            pindex[index * 2 + 1] = index + 1;
        }

        DrawLines(pvertex, vcount, pindex, icount);
    }

    void DrawLineStrip(const D3DVertex* pvertex, int vcount)
    {
        int icount = (vcount - 1) * 2;
        MeshIndex* pindex = GetIndexBuffer(icount);

        for (int index = 0; index < vcount - 1; index++) {
            pindex[index * 2    ] = index;
            pindex[index * 2 + 1] = index + 1;
        }

        DrawLines(pvertex, vcount, pindex, icount);
    }

    void DrawLines(const Vertex* pvertex, int vcount, const MeshIndex* pindex, int icount)
    {
        if (icount != 0) {
            Mode3D();
            m_pdevice3D->DrawLines(pvertex, vcount, pindex, icount);
        }
    }

    void DrawLines(const VertexL*  pvertex, int vcount, const MeshIndex* pindex, int icount)
    {
        if (icount != 0) {
            Mode3D();
            m_pdevice3D->DrawLines(pvertex, vcount, pindex, icount);
        }
    }

    void DrawLines(const VertexScreen*  pvertex, int vcount, const MeshIndex* pindex, int icount)
    {
        if (icount != 0) {
            Mode3D();
            m_pdevice3D->DrawLines(pvertex, vcount, pindex, icount);
        }
    }

    void DrawLines(const D3DVertex*  pvertex, int vcount, const MeshIndex* pindex, int icount)
    {
        Mode3D();
        m_pdevice3D->DrawLines(pvertex, vcount, pindex, icount);
    }

    void DrawPoints(const Vertex* pvertex, int vcount)
    {
        if (vcount != 0) {
            Mode3D();
            m_pdevice3D->DrawPoints(pvertex, vcount);
        }
    }

    void DrawPoints(const VertexL* pvertex, int vcount)
    {
        if (vcount != 0) {
            Mode3D();
            m_pdevice3D->DrawPoints(pvertex, vcount);
        }
    }

    void DrawPoints(const VertexScreen* pvertex, int vcount)
    {
        if (vcount != 0) {
            Mode3D();
            m_pdevice3D->DrawPoints(pvertex, vcount);
        }
    }

    void DrawPoints(const D3DVertex* pvertex, int vcount)
    {
        Mode3D();
        m_pdevice3D->DrawPoints(pvertex, vcount);
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Vector Rendering Calls
    //
    //////////////////////////////////////////////////////////////////////////////

    void DrawTriangles(const TVector<Vertex>& vertices, const TVector<MeshIndex>& indices)
    {
        DrawTriangles(&(vertices[0]), vertices.GetCount(), &(indices[0]), indices.GetCount());
    }

	//NEW RENDER PATH
	void DrawTriangles(	const CVBIBManager::SVBIBHandle * phVB, 
						const CVBIBManager::SVBIBHandle * phIB )
	{
		if (phIB->dwNumElements != 0) 
		{
            Mode3D();
            m_pdevice3D->DrawTriangles( D3DPT_TRIANGLELIST, phVB, phIB );
		}
	}
	
    void DrawTriangles(const TVector<VertexL>& vertices, const TVector<MeshIndex>& indices)
    {
        DrawTriangles(&(vertices[0]), vertices.GetCount(), &(indices[0]), indices.GetCount());
    }

    void DrawTriangles(const TVector<D3DVertex>& vertices, const TVector<MeshIndex>& indices)
    {
        DrawTriangles(&(vertices[0]), vertices.GetCount(), &(indices[0]), indices.GetCount());
    }

    void DrawLines(const TVector<Vertex>& vertices, const TVector<MeshIndex>& indices)
    {
        DrawLines(&(vertices[0]), vertices.GetCount(), &(indices[0]), indices.GetCount());
    }

    void DrawLines(const TVector<VertexL>& vertices, const TVector<MeshIndex>& indices)
    {
        DrawLines(&(vertices[0]), vertices.GetCount(), &(indices[0]), indices.GetCount());
    }

    void DrawLines(const TVector<D3DVertex>& vertices, const TVector<MeshIndex>& indices)
    {
        DrawLines(&(vertices[0]), vertices.GetCount(), &(indices[0]), indices.GetCount());
    }

    void DrawPoints(const TVector<Vertex>& vertices)
    {
        DrawPoints(&(vertices[0]), vertices.GetCount());
    }

    void DrawPoints(const TVector<VertexL>& vertices)
    {
        DrawPoints(&(vertices[0]), vertices.GetCount());
    }

    void DrawPoints(const TVector<D3DVertex>& vertices)
    {
        DrawPoints(&(vertices[0]), vertices.GetCount());
    }
    
    //////////////////////////////////////////////////////////////////////////////
    //
    // Add a new Decal
    //
    //////////////////////////////////////////////////////////////////////////////

    Decal& AddDecal(TVector<DecalSet>& vdecalSet, Surface* psurface)
    {
        //
        // find the associated decal set
        //

        int countDecalSets = vdecalSet.GetCount();
		// mdvalley: Define that out here.
		int indexSet;
        for(indexSet = 0; indexSet < countDecalSets; indexSet++) {
            const DecalSet& set = vdecalSet[indexSet];

            if (psurface == set.m_psurface) {
                break;
            }
        }

        //
        // Add a new decal set
        //

        if (indexSet == countDecalSets) {
            vdecalSet.PushEnd();
            vdecalSet.Get(indexSet).m_psurface = psurface;
        }

        DecalSet& set = vdecalSet.Get(indexSet);

        //
        // Return a reference to the newly created decal
        //

        set.m_vdecal.PushEnd();
        return set.m_vdecal.Get(set.m_vdecal.GetCount() - 1);
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Draw a Decal so that it faces the eye point and lies along a direction vector
    //
    //////////////////////////////////////////////////////////////////////////////

    float DrawDecal(
        Surface*      psurface,
        const Color&  color,
        const Vector& positionLocal,
        const Vector& forwardLocal,
        const Vector& rightLocal,
        float         scale,
        float         angle,
        BlendMode     blendMode
    ) {
        ZAssert(
               blendMode == BlendModeSourceAlpha
            || blendMode == BlendModeAdd
        );

        const Matrix& mat = GetLocalToEyeMatrix();

        Vector position = mat.Transform(positionLocal);

        if (position.Z() < 0) {
            Decal& decal =
                AddDecal(
                      (blendMode == BlendModeSourceAlpha)
                    ? m_vdecalSetOpaque
                    : m_vdecalSet,
                    psurface
                );

            float sizeScale = 4.0f / (position.Z() * position.Z());

            float scaleMat = mat.GetScale();

            decal.m_position = position;
            decal.m_color    = color;
            decal.m_angle    = angle;
            decal.m_scale    = scaleMat * scale;

            if (forwardLocal.IsZero()) {
                decal.m_forward = Vector(0, 0, 0);

                return sizeScale * decal.m_scale * decal.m_scale;
            } else {
                decal.m_forward = scaleMat * mat.TransformDirection(forwardLocal);

                if (rightLocal.IsZero()) {
                    Vector right         = decal.m_forward.GetOrthogonalVector();
                    float  lengthForward = forwardLocal.Length();
                    float  lengthRight   = decal.m_scale * lengthForward;

                    decal.m_right = lengthRight * right.Normalize();
                    return sizeScale * lengthForward * lengthRight;
                } else {
                    decal.m_right = scaleMat * mat.TransformDirection(rightLocal);

                    return sizeScale * decal.m_right.Length() * decal.m_forward.Length();
                }
            }
        }

        return 0;
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Decal Drawing
    //
    //////////////////////////////////////////////////////////////////////////////

    void DrawVDecalSet(TVector<DecalSet>& vdecalSet)
    {
        //
        // Iterate through the decal sets
        //

        int countDecalSets = vdecalSet.GetCount();
        for(int indexSet = 0; indexSet < countDecalSets; indexSet++) 
		{
            DecalSet& set = vdecalSet.Get(indexSet);
            int countDecal = set.m_vdecal.GetCount();

            if (countDecal > 0) 
			{


                SetTexture(set.m_psurface, false);

                VertexL*   pvertex = GetVertexLBuffer(countDecal * 4);
                MeshIndex* pindex  = GetIndexBuffer(countDecal * 6);
				// mdvalley: Another moved definition
				int index;

                for (index = 0; index < countDecal; index++) 
				{
                    set.m_vdecal[index].GetVertices(pvertex + index * 4);

                    pindex[index * 6 + 0] = index * 4 + 0;
                    pindex[index * 6 + 1] = index * 4 + 2;
                    pindex[index * 6 + 2] = index * 4 + 1;
                    pindex[index * 6 + 3] = index * 4 + 0;
                    pindex[index * 6 + 4] = index * 4 + 3;
                    pindex[index * 6 + 5] = index * 4 + 2;
                }

               	UpdateState();

                m_pdevice3D->DrawTriangles( &pvertex[0],
						                    index * 4,
											&pindex[0],
											index * 6 );

                set.m_vdecal.SetCount(0);
            }
        }
    }

    void DrawCachedDecals()
    {
        //
        // Render States
        //

        SetCullMode(CullModeNone, false);
        SetShadeMode(ShadeModeFlat, false);
        SetTransform(Matrix::GetIdentity(),Matrix::GetIdentity());

        //
        // Opaque decals
        //

        SetBlendMode(BlendModeSourceAlpha, false);
        SetZWrite(true, false);

        DrawVDecalSet(m_vdecalSetOpaque);


        //
        // Emissive Transparent decals
        //

        SetBlendMode(BlendModeAdd, false);
        SetZWrite(false, false);

        DrawVDecalSet(m_vdecalSet);



    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Performance Counters
    //
    //////////////////////////////////////////////////////////////////////////////

    #ifdef EnablePerformanceCounters

        int GetPerformanceCounter(Counter counter)
        {
            if (counter == CounterDrawStrings)
                return m_countDrawString;
            else if (counter == CounterDrawStringChars)
                return m_countDrawStringChars;

            return m_pdevice3D->GetPerformanceCounter(counter);
        }

        void ResetPerformanceCounters()
        {
            m_countDrawString = 0;
            m_countDrawStringChars = 0;

            m_pdevice3D->ResetPerformanceCounters();
        }

    #endif
};

//////////////////////////////////////////////////////////////////////////////
//
// Constructor
//
//////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////////////////////////
// CreateContextImpl()
// A particular context used to be associated with a particular surface usually the highest
// level pane which would be whole window.
// Now, we just pass in the size of the window to the constructor.
////////////////////////////////////////////////////////////////////////////////////////////////////
TRef<PrivateContext> CreateContextImpl( PrivateSurface* psurface )
{
	return new ContextImpl( psurface );
}
