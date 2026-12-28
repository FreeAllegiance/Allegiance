
#include "pch.h"
#include "downloader.h"

std::shared_ptr<DownloadHandle> Downloader::Download(std::string path)
{
    auto handle = std::make_shared<DownloadHandle>(path);
    handle->Initiate();

    return handle;
}

DownloadHandle::DownloadHandle(const std::string& path) :
    m_strDownloadPath(path),
    m_bDone(false),
    m_bFinished(false),
    m_strErrorMessage("")
{
}

void DownloadHandle::Initiate()
{
    m_pSession = std::unique_ptr<IHTTPSession>(CreateHTTPSession(this));
    if (!m_pSession) {
        m_strErrorMessage = "Failed to initialize HTTP.";
        m_bFinished = true;
        return;
    }

    const char * szFileList[] = { m_strDownloadPath.c_str(), "temp.cfg", NULL };
    PathString pathEXE(PathString::GetCurrentDirectory());

    m_pSession->InitiateDownload(szFileList, pathEXE); // . means EXE path
}

void DownloadHandle::Update()
{
    if (!m_bFinished && !m_pSession->ContinueDownload()) {
        m_bFinished = true;
    }
}

const std::string& DownloadHandle::GetResultFilePath()
{
    if (!m_bDone) {
        throw DownloadException(std::string("Download failed: ") + m_strErrorMessage);
    }

    return m_strResultFilePath;
}

void DownloadHandle::OnError(char * szErrorMessage)
{
    m_strErrorMessage = szErrorMessage;
    m_bFinished = true;
}

bool DownloadHandle::OnFileCompleted(char * szFileName)
{
    PathString pathEXE(PathString::GetCurrentDirectory());
    m_strResultFilePath = std::string(pathEXE) + "/" + szFileName;
    m_bDone = true;
    m_bFinished = true;
    return true; // true means don't retry download
}
