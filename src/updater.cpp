#include "updater.h"
#include <winhttp.h>
#include <shellapi.h>
#include <vector>
#include <sstream>

namespace nv {

namespace {

bool ParseHttpsUrl(const std::wstring& url, std::wstring& host, std::wstring& path, INTERNET_PORT& port) {
    URL_COMPONENTSW uc{};
    uc.dwStructSize = sizeof(uc);
    wchar_t hBuf[256]{};
    wchar_t pBuf[2048]{};
    uc.lpszHostName = hBuf; uc.dwHostNameLength = 256;
    uc.lpszUrlPath = pBuf; uc.dwUrlPathLength = 2048;
    if (!WinHttpCrackUrl(url.c_str(), static_cast<DWORD>(url.size()), 0, &uc)) return false;
    host = hBuf;
    path = pBuf;
    port = uc.nPort ? uc.nPort : INTERNET_DEFAULT_HTTPS_PORT;
    return uc.nScheme == INTERNET_SCHEME_HTTPS;
}

bool HttpGetString(const std::wstring& url, std::string& outBody, DWORD& outStatus) {
    outBody.clear();
    outStatus = 0;
    std::wstring host, path;
    INTERNET_PORT port = INTERNET_DEFAULT_HTTPS_PORT;
    if (!ParseHttpsUrl(url, host, path, port)) return false;

    HINTERNET hSess = WinHttpOpen(L"NetView-Updater/0.0.4", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                  WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSess) return false;
    DWORD redir = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
    WinHttpSetOption(hSess, WINHTTP_OPTION_REDIRECT_POLICY, &redir, sizeof(redir));
    WinHttpSetTimeouts(hSess, 8000, 8000, 10000, 15000);

    HINTERNET hConn = WinHttpConnect(hSess, host.c_str(), port, 0);
    if (!hConn) { WinHttpCloseHandle(hSess); return false; }

    HINTERNET hReq = WinHttpOpenRequest(hConn, L"GET", path.c_str(), nullptr,
                                        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                        WINHTTP_FLAG_SECURE);
    if (!hReq) { WinHttpCloseHandle(hConn); WinHttpCloseHandle(hSess); return false; }

    const wchar_t* hdrs = L"Accept: application/vnd.github+json\r\n";
    bool ok = WinHttpSendRequest(hReq, hdrs, static_cast<DWORD>(-1), WINHTTP_NO_REQUEST_DATA, 0, 0, 0) == TRUE &&
              WinHttpReceiveResponse(hReq, nullptr) == TRUE;
    if (ok) {
        DWORD sz = sizeof(DWORD);
        WinHttpQueryHeaders(hReq, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                            WINHTTP_HEADER_NAME_BY_INDEX, &outStatus, &sz, WINHTTP_NO_HEADER_INDEX);
        DWORD avail = 0;
        while (WinHttpQueryDataAvailable(hReq, &avail) && avail > 0) {
            std::vector<char> buf(avail);
            DWORD read = 0;
            if (WinHttpReadData(hReq, buf.data(), avail, &read) && read > 0) {
                outBody.append(buf.data(), read);
                if (outBody.size() > 2 * 1024 * 1024) break;
            } else break;
        }
    }
    WinHttpCloseHandle(hReq);
    WinHttpCloseHandle(hConn);
    WinHttpCloseHandle(hSess);
    return ok && outStatus >= 200 && outStatus < 300;
}

std::string UnescapeJsonString(const std::string& raw) {
    std::string out;
    out.reserve(raw.size());
    for (size_t i = 0; i < raw.size(); ++i) {
        if (raw[i] == '\\' && i + 1 < raw.size()) {
            char n = raw[++i];
            if (n == 'n') out.push_back('\n');
            else if (n == 'r') continue;
            else if (n == 't') out.push_back('\t');
            else out.push_back(n);
        } else {
            out.push_back(raw[i]);
        }
    }
    return out;
}

bool ExtractJsonStringField(const std::string& json, const std::string& key, size_t startPos, std::string& outVal) {
    std::string pat = "\"" + key + "\"";
    size_t pos = json.find(pat, startPos);
    if (pos == std::string::npos) return false;
    pos = json.find(':', pos + pat.size());
    if (pos == std::string::npos) return false;
    pos = json.find('"', pos + 1);
    if (pos == std::string::npos) return false;
    std::string raw;
    for (size_t i = pos + 1; i < json.size(); ++i) {
        if (json[i] == '\\' && i + 1 < json.size()) {
            raw.push_back(json[i]);
            raw.push_back(json[++i]);
        } else if (json[i] == '"') {
            outVal = UnescapeJsonString(raw);
            return true;
        } else {
            raw.push_back(json[i]);
        }
    }
    return false;
}

std::wstring NormalizeVersion(const std::wstring& s) {
    std::wstring out;
    for (wchar_t ch : s) {
        if ((ch >= L'0' && ch <= L'9') || ch == L'.') out.push_back(ch);
    }
    return out;
}

} // namespace

AppUpdater::AppUpdater() = default;
AppUpdater::~AppUpdater() {
    if (m_worker.joinable()) m_worker.join();
}

int AppUpdater::CompareVersions(const std::wstring& a, const std::wstring& b) {
    auto parse = [](const std::wstring& v) {
        std::vector<int> parts(3, 0);
        std::wstring clean = NormalizeVersion(v);
        std::wstringstream ss(clean);
        std::wstring tok;
        int idx = 0;
        while (std::getline(ss, tok, L'.') && idx < 3) {
            parts[idx++] = _wtoi(tok.c_str());
        }
        return parts;
    };
    auto pa = parse(a);
    auto pb = parse(b);
    for (int i = 0; i < 3; ++i) {
        if (pa[i] < pb[i]) return -1;
        if (pa[i] > pb[i]) return 1;
    }
    return 0;
}

UpdateInfo AppUpdater::GetInfo() {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_info;
}

void AppUpdater::NotifyUi() {
    if (m_notifyHwnd) PostMessageW(m_notifyHwnd, WM_UPDATE_STATUS, 0, 0);
}

void AppUpdater::CheckForUpdatesAsync() {
    if (m_busy.exchange(true)) return;
    if (m_worker.joinable()) m_worker.join();
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_info.state = UpdateState::Checking;
        m_info.errorMsg.clear();
    }
    NotifyUi();
    m_worker = std::thread(&AppUpdater::CheckWorker, this);
}

void AppUpdater::CheckWorker() {
    std::string body;
    DWORD status = 0;
    bool ok = HttpGetString(L"https://api.github.com/repos/pouyaabsalan/NetView/releases/latest", body, status);
    if (!ok || body.empty()) {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_info.state = UpdateState::Error;
        m_info.errorMsg = L"Network / GitHub API error";
        m_busy.store(false);
        NotifyUi();
        return;
    }

    std::string tag, relNotes, htmlUrl;
    ExtractJsonStringField(body, "tag_name", 0, tag);
    ExtractJsonStringField(body, "body", 0, relNotes);
    ExtractJsonStringField(body, "html_url", 0, htmlUrl);

    std::string setupUrl, portableUrl;
    size_t pos = 0;
    while ((pos = body.find("\"browser_download_url\"", pos)) != std::string::npos) {
        std::string url;
        if (ExtractJsonStringField(body, "browser_download_url", pos, url)) {
            if (url.find("NetView-Setup") != std::string::npos) setupUrl = url;
            else if (url.find("NetView.exe") != std::string::npos) portableUrl = url;
        }
        pos += 22;
    }

    std::wstring wVer = NormalizeVersion(Utf8ToWide(tag));
    int cmp = CompareVersions(kAppVersion, wVer);

    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_info.latestVersion = wVer;
        m_info.releaseNotes = Utf8ToWide(relNotes);
        m_info.releasePageUrl = Utf8ToWide(htmlUrl);
        m_info.setupDownloadUrl = Utf8ToWide(setupUrl);
        m_info.portableDownloadUrl = Utf8ToWide(portableUrl);
        m_info.state = (cmp < 0 && !wVer.empty()) ? UpdateState::Available : UpdateState::UpToDate;
    }
    m_busy.store(false);
    NotifyUi();
}

void AppUpdater::DownloadAndApplyAsync(bool preferPortable) {
    if (m_busy.exchange(true)) return;
    if (m_worker.joinable()) m_worker.join();
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_info.state = UpdateState::Downloading;
        m_info.downloadProgress = 0;
    }
    NotifyUi();
    m_worker = std::thread(&AppUpdater::DownloadWorker, this, preferPortable);
}

void AppUpdater::DownloadWorker(bool preferPortable) {
    std::wstring url;
    bool usePortable = preferPortable;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (usePortable && !m_info.portableDownloadUrl.empty()) url = m_info.portableDownloadUrl;
        else if (!m_info.setupDownloadUrl.empty()) { url = m_info.setupDownloadUrl; usePortable = false; }
        else if (!m_info.portableDownloadUrl.empty()) { url = m_info.portableDownloadUrl; usePortable = true; }
    }

    if (url.empty()) {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_info.state = UpdateState::Error;
        m_info.errorMsg = L"No downloadable binary found";
        m_busy.store(false);
        NotifyUi();
        return;
    }

    std::wstring host, path;
    INTERNET_PORT port = INTERNET_DEFAULT_HTTPS_PORT;
    if (!ParseHttpsUrl(url, host, path, port)) {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_info.state = UpdateState::Error;
        m_busy.store(false);
        NotifyUi();
        return;
    }

    std::wstring dstPath;
    if (usePortable) {
        dstPath = GetExePath() + L".new";
    } else {
        wchar_t tmpDir[MAX_PATH]{};
        GetTempPathW(MAX_PATH, tmpDir);
        dstPath = std::wstring(tmpDir) + L"NetView-Setup-Update.exe";
    }

    HINTERNET hSess = WinHttpOpen(L"NetView-Updater/0.0.4", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                  WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    bool success = false;
    if (hSess) {
        DWORD redir = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
        WinHttpSetOption(hSess, WINHTTP_OPTION_REDIRECT_POLICY, &redir, sizeof(redir));
        HINTERNET hConn = WinHttpConnect(hSess, host.c_str(), port, 0);
        if (hConn) {
            HINTERNET hReq = WinHttpOpenRequest(hConn, L"GET", path.c_str(), nullptr,
                                                WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
            if (hReq) {
                if (WinHttpSendRequest(hReq, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
                    WinHttpReceiveResponse(hReq, nullptr)) {
                    DWORD totalLen = 0, sz = sizeof(DWORD);
                    WinHttpQueryHeaders(hReq, WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER,
                                        WINHTTP_HEADER_NAME_BY_INDEX, &totalLen, &sz, WINHTTP_NO_HEADER_INDEX);

                    HANDLE hFile = CreateFileW(dstPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
                    if (hFile != INVALID_HANDLE_VALUE) {
                        DWORD downloaded = 0, avail = 0;
                        int lastPct = -1;
                        success = true;
                        while (WinHttpQueryDataAvailable(hReq, &avail) && avail > 0) {
                            std::vector<BYTE> buf(avail);
                            DWORD read = 0;
                            if (WinHttpReadData(hReq, buf.data(), avail, &read) && read > 0) {
                                DWORD written = 0;
                                if (!WriteFile(hFile, buf.data(), read, &written, nullptr) || written != read) {
                                    success = false; break;
                                }
                                downloaded += read;
                                if (totalLen > 0) {
                                    int pct = static_cast<int>((static_cast<uint64_t>(downloaded) * 100ULL) / totalLen);
                                    pct = std::clamp(pct, 0, 100);
                                    if (pct != lastPct) {
                                        lastPct = pct;
                                        { std::lock_guard<std::mutex> lock(m_mutex); m_info.downloadProgress = pct; }
                                        NotifyUi();
                                    }
                                }
                            } else break;
                        }
                        CloseHandle(hFile);
                        if (!success || downloaded < 100000) {
                            DeleteFileW(dstPath.c_str());
                            success = false;
                        }
                    }
                }
                WinHttpCloseHandle(hReq);
            }
            WinHttpCloseHandle(hConn);
        }
        WinHttpCloseHandle(hSess);
    }

    if (!success) {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_info.state = UpdateState::Error;
        m_info.errorMsg = L"Download failed";
        m_busy.store(false);
        NotifyUi();
        return;
    }

    // Apply update cleanly while keeping data intact
    if (usePortable) {
        std::wstring curExe = GetExePath();
        std::wstring cmd = L"/c timeout /t 2 /nobreak >nul & move /y \"" + dstPath + L"\" \"" + curExe +
                           L"\" & start \"\" \"" + curExe + L"\"";
        ShellExecuteW(nullptr, L"open", L"cmd.exe", cmd.c_str(), nullptr, SW_HIDE);
    } else {
        ShellExecuteW(nullptr, L"open", dstPath.c_str(), L"/silent /launch", nullptr, SW_SHOWNORMAL);
    }

    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_info.downloadProgress = 100;
        m_info.state = UpdateState::ReadyToRestart;
    }
    m_busy.store(false);
    NotifyUi();
}

} // namespace nv
