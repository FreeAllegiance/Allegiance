#pragma once

#include <functional>
#include <list>
#include <new>

#include "event.h"
#include "sol.hpp"

//////////////////////////////////////////////////////////////////////////////
//
// What belongs to a script and is kept by the game
//
// The values, images and listeners that a script makes can hold functions of
// that script. Letting go of one after the script's Lua state is closed reads
// and writes freed memory. Most of them go away with the script's image, but
// the game must let go of the ones it keeps itself: listeners on an event of
// the game, and values that a script passed to a function of the game.
//
//////////////////////////////////////////////////////////////////////////////

// Calls it while the script closes, when its functions can still be let go.
inline void AtScriptClose(lua_State* L, std::function<void()> fnClose)
{
    typedef std::function<void()> Callback;

    // Lua calls __gc of everything it still has before it frees anything, and what the registry holds stays until then
    luaL_checkstack(L, 3, "a function for when the script closes");
    new (lua_newuserdata(L, sizeof(Callback))) Callback(std::move(fnClose));
    lua_newtable(L);
    lua_pushcfunction(L, [](lua_State* pclosing) -> int {
        Callback* pfn = (Callback*)lua_touserdata(pclosing, 1);
        (*pfn)();
        pfn->~Callback();
        return 0;
    });
    lua_setfield(L, -2, "__gc");
    lua_setmetatable(L, -2);
    luaL_ref(L, LUA_REGISTRYINDEX);
}

// A script's own copy of an event of the game, which lasts longer than the script. The script's listeners are on this one.
class ScriptEventSource : public IEventSource {
private:
    // It knows the copy without keeping it alive.
    class Listener : public IEventSink {
    private:
        ScriptEventSource* m_pcopy;

    public:
        Listener(ScriptEventSource* pcopy) : m_pcopy(pcopy) {}

        bool OnEvent(IEventSource* pevent) override
        {
            m_pcopy->Trigger();
            return true;
        }
    };

    TRef<IEventSource>          m_psource;      // the game's
    TRef<IEventSink>            m_plistener;
    std::list<TRef<IEventSink>> m_listeners;    // the script's
    bool                        m_bOpen = true;

    void Trigger()
    {
        // a listener can close the script, or be one that is removed
        TRef<IEventSource> pthis = this;
        const std::list<TRef<IEventSink>> listeners = m_listeners;
        for (const TRef<IEventSink>& plistener : listeners) {
            if (m_bOpen && !plistener->OnEvent(this))
                RemoveSink(plistener);
        }
    }

public:
    ScriptEventSource(IEventSource* psource) :
        m_psource(psource),
        m_plistener(new Listener(this))
    {
        m_psource->AddSink(m_plistener);
    }

    ~ScriptEventSource()
    {
        Close();
    }

    // The copy that a script gets. It works until the script closes, also if the script itself doesn't keep it.
    static TRef<IEventSource> Create(lua_State* L, IEventSource* psource)
    {
        TRef<ScriptEventSource> pcopy = new ScriptEventSource(psource);
        AtScriptClose(L, [pcopy]() { pcopy->Close(); });
        return (IEventSource*)(ScriptEventSource*)pcopy;
    }

    void Close()
    {
        if (!m_bOpen)
            return;
        m_bOpen = false;
        m_psource->RemoveSink(m_plistener);

        // out of the list first, because a listener that goes away can still ask to be removed
        std::list<TRef<IEventSink>> listeners;
        listeners.swap(m_listeners);
    }

    void AddSink(IEventSink* psink) override
    {
        TRef<IEventSink> pnew = psink;
        if (m_bOpen)
            m_listeners.push_front(pnew);   // the newest is first, as in EventSourceImpl
    }

    void RemoveSink(IEventSink* psink) override
    {
        // without a TRef, because it can be on its way out
        for (auto it = m_listeners.begin(); it != m_listeners.end(); ++it) {
            if ((IEventSink*)*it == psink) {
                m_listeners.erase(it);
                return;
            }
        }
    }
};
