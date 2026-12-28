#pragma once;

#include <memory>
#include <string>

class DownloadException : public std::runtime_error {

public:
    using std::runtime_error::runtime_error;
};

// Call Update regularly, such as once per frame, until IsFinished. Deleting the handle cancels the download.
class DownloadHandle : public IHTTPSessionSink {
private:
    bool m_bDone;
    bool m_bFinished;
    std::string m_strErrorMessage;

    std::string m_strDownloadPath;
    std::string m_strResultFilePath;

    std::unique_ptr<IHTTPSession> m_pSession;

public:
    DownloadHandle(const std::string& path);

    void Initiate();

    void Update();

    // True after success and after failure. GetResultFilePath throws after a failure.
    bool IsFinished() const { return m_bFinished; }

    const std::string& GetResultFilePath();

    void OnError(char * szErrorMessage);
    bool OnFileCompleted(char * szFileName);
};

class Downloader {
public:
    std::shared_ptr<DownloadHandle> Download(std::string path);
};