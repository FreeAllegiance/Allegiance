#ifndef _windowframe_h_
#define _windowframe_h_

#include "hudparts.h"

// A window that has one script for its contents. The bar can be in the same script or another one.
class WindowFrame : public IObject
{
    TRef<HudPart>   m_ppart;
    HudPart::BoxRef m_pbox;

public:
    WindowFrame(const char* szName, const char* szTitle, HudScreen screen, HudPart::Corner corner) :
        m_ppart(new HudPart(szName, szTitle, screen, corner))
    {
    }

    HudPart* GetPart() const { return m_ppart; }

    void AddTo(std::map<std::string, std::shared_ptr<Exposer>>& map)
    {
        m_pbox = m_ppart->AddTo(map);
    }

    void AddBarTo(std::map<std::string, std::shared_ptr<Exposer>>& map)
    {
        m_ppart->AddHandlesTo(map);
        map["Bar of"] = TypeExposer<std::string>::Create(m_ppart->GetName());
    }

    void Update(bool bShows, bool bPointer)
    {
        m_ppart->SetPointer(bPointer);
        m_ppart->Update(bShows ? m_pbox : nullptr);
    }
};

#endif
