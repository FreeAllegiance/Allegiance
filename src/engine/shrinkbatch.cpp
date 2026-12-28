#include "shrinkbatch.h"

#include <algorithm>
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include "base.h"
#include "PictureLoader.h"

namespace {
    const size_t c_cMaxThreads = 8;

    // Each picture keeps its file mapped until it is finished, and this is a 32 bit program.
    const size_t c_cMaxJobs = 32;

    struct Job {
        // set by the main thread
        TEXHANDLE               htexture;
        IDirect3DSurface9*      pheld;          // the texture stays until its picture is in it
        TRef<IObject>           pobjectMemory;  // main thread only, its count isn't thread safe
        D3DFORMAT               format;
        WinPoint                sizeSource;
        int                     pitchSource;
        const BYTE*             pdata;
        UINT                    width;
        UINT                    height;

        // set by a worker before bDone
        Picture                 picture;
        HRESULT                 hr;
        bool                    bDone;          // guarded by Batch::m_mutex

        // the same options as the shrinking in surface.cpp, where these pictures would go without this
        void Shrink()
        {
            PictureOptions options;
            options.width  = (int)width;
            options.height = (int)height;
            const RawPicture raw = { format, sizeSource.X(), sizeSource.Y(), pitchSource, pdata };
            hr = LoadPicture(raw, options, picture);
        }
    };

    class Batch {
    private:
        std::mutex                       m_mutex;
        std::condition_variable          m_cvWork;
        std::condition_variable          m_cvDone;
        std::deque<Job*>                 m_waiting;     // guarded by m_mutex
        bool                             m_bStop;       // guarded by m_mutex
        std::deque<std::unique_ptr<Job>> m_jobs;        // main thread only, oldest first
        std::vector<std::thread>         m_threads;

        void Work()
        {
            std::unique_lock<std::mutex> lock(m_mutex);
            while (true) {
                m_cvWork.wait(lock, [this] { return m_bStop || !m_waiting.empty(); });
                if (m_waiting.empty())
                    return;
                Job* pjob = m_waiting.front();
                m_waiting.pop_front();
                lock.unlock();

                pjob->Shrink();

                lock.lock();
                pjob->bDone = true;
                m_cvDone.notify_one();
            }
        }

        void FinishOldest()
        {
            std::unique_ptr<Job> pjob = std::move(m_jobs.front());
            m_jobs.pop_front();
            {
                std::unique_lock<std::mutex> lock(m_mutex);
                m_cvDone.wait(lock, [&] { return pjob->bDone; });
            }

            if (FAILED(pjob->hr)) {
                // out of memory, with the other threads at work: once more, alone
                debugf("ShrinkBatch: shrinking a picture on the main thread, hr=0x%08x\n", pjob->hr);
                pjob->Shrink();
            }
            if (SUCCEEDED(pjob->hr))
                pjob->hr = CVRAMManager::Get()->FillTexture(pjob->htexture, pjob->picture);
            if (FAILED(pjob->hr))
                debugf("ShrinkBatch: a picture can't be shrunk, hr=0x%08x\n", pjob->hr);
            pjob->pheld->Release();
        }

    public:
        Batch() :
            m_bStop(false)
        {
            size_t cThreads = std::thread::hardware_concurrency();
            cThreads = std::min(c_cMaxThreads, cThreads > 2 ? cThreads - 1 : 1);
            m_threads.reserve(cThreads);
            try {
                while (m_threads.size() < cThreads)
                    m_threads.emplace_back([this] { Work(); });
            } catch (const std::exception&) {
                // make do with the threads that started; without any, Add refuses
            }
        }

        ~Batch()
        {
            while (!m_jobs.empty())
                FinishOldest();
            {
                std::lock_guard<std::mutex> lock(m_mutex);
                m_bStop = true;
            }
            m_cvWork.notify_all();
            for (std::thread& thread : m_threads)
                thread.join();
        }

        bool Add(TEXHANDLE htexture, IDirect3DSurface9* pheld, D3DFORMAT format, const WinPoint& sizeSource, int pitch,
                 const BYTE* pdata, IObject* pobjectMemory)
        {
            if (format != D3DFMT_R5G6B5 && format != D3DFMT_A1R5G5B5)
                return false;

            // VRAMManager falls back to another format if the card doesn't support the one asked for.
            D3DSURFACE_DESC desc;
            if (m_threads.empty() || !CVRAMManager::Get()->GetTextureDesc(htexture, &desc) || desc.Format != format)
                return false;

            while (m_jobs.size() >= c_cMaxJobs)
                FinishOldest();

            std::unique_ptr<Job> pjob(new Job());
            pjob->htexture      = htexture;
            pheld->AddRef();
            pjob->pheld         = pheld;
            pjob->pobjectMemory = pobjectMemory;
            pjob->format        = format;
            pjob->sizeSource    = sizeSource;
            pjob->pitchSource   = pitch;
            pjob->pdata         = pdata;
            pjob->width         = desc.Width;
            pjob->height        = desc.Height;

            {
                std::lock_guard<std::mutex> lock(m_mutex);
                m_waiting.push_back(pjob.get());
            }
            m_jobs.push_back(std::move(pjob));
            m_cvWork.notify_one();
            return true;
        }
    };

    std::unique_ptr<Batch> g_pbatch;
}

ShrinkBatch::ShrinkBatch()
{
    ZAssert(!g_pbatch);
    g_pbatch.reset(new Batch());
}

ShrinkBatch::~ShrinkBatch()
{
    g_pbatch.reset();
}

bool ShrinkBatch::IsActive()
{
    return g_pbatch != nullptr;
}

bool ShrinkBatch::Add(TEXHANDLE htexture, D3DFORMAT format, const WinPoint& sizeSource, int pitch,
                      const BYTE* pdata, IObject* pobjectMemory)
{
    TRef<IDirect3DSurface9> pheld;
    return g_pbatch && SUCCEEDED(CVRAMManager::Get()->HoldTexture(htexture, &pheld)) &&
           g_pbatch->Add(htexture, pheld, format, sizeSource, pitch, pdata, pobjectMemory);
}
