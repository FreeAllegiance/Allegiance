#ifndef _panelareas_h_
#define _panelareas_h_

#include <markernames.h>

//////////////////////////////////////////////////////////////////////////////
//
// Where the panels of the new screens are, so that no name in space lies
// under one (DrawModernNames in radarimage.cpp). The names are drawn before
// the panels, so they get the places of the last frame.
//
// These are the places of the boxes, texts and pictures that the scripts
// really drew. The size of a script's image doesn't tell: each one starts at
// the corner of the window, and the live base is a single one. Text without
// a box counts too. Of the round gauges only the words do.
//
//////////////////////////////////////////////////////////////////////////////

namespace PanelAreas
{
    // Once per frame, before anything is drawn
    void StartFrame();

    // The places in the last frame, in pixels of the window, down from its top left corner
    const std::vector<NameArea>& GetLast();

    enum class Keep
    {
        EachPart,   // the names keep off every box, text and picture
        Block,      // and off the gaps between them
        Words,      // only off the texts, and a little room beside them
    };

    // What is drawn as long as this exists is a panel.
    class Watch : private IDrawListener {
    private:
        Context* m_pcontext;
        Keep     m_keep;
        std::vector<NameArea> m_block;
        std::vector<NameArea> m_drawn;

        void Add(const Rect& rect);
        void AddDrawn(const Rect& rect);

        void OnDrawString(const Rect& rect, const Rect& rectVisible, const Color& color, const ZString& str) override;
        void OnDrawImage(const Rect& rect, const Rect& rectVisible) override;
        void OnFillRect(const Rect& rect, const Rect& rectVisible, const Color& color) override;

    public:
        Watch(Context* pcontext, Keep keep);
        ~Watch();
        Watch(const Watch&) = delete;
        Watch& operator=(const Watch&) = delete;

        // Every box, text and picture that was drawn so far, whatever it keeps the names off
        void TakeDrawn(std::vector<NameArea>& areas) { areas.swap(m_drawn); }
    };

    // An image with panels all over it, which don't make one block
    TRef<Image> CreateWatchedImage(Image* pimage);
}

#endif
