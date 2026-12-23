#import <Cocoa/Cocoa.h>
#include "mac_sys.h"
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <libproc.h>
#include <mach-o/dyld.h>
#include <net/if.h>
#include <net/if_dl.h>
#include <net/route.h>
#include <sys/sysctl.h>
#include <unistd.h>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <tuple>

namespace nv::mac_os {

std::string GetExePath() {
    uint32_t sz = 0;
    _NSGetExecutablePath(nullptr, &sz);
    std::string buf(sz, '\0');
    if (_NSGetExecutablePath(&buf[0], &sz) == 0) {
        if (!buf.empty() && buf.back() == '\0') buf.pop_back();
        return buf;
    }
    return "NetView";
}

bool IsRootNow() { return geteuid() == 0; }

std::string ResolveDataDir(bool portableMode) {
    if (portableMode) {
        std::filesystem::path ep(GetExePath());
        std::string local = (ep.parent_path() / "data").string();
        std::error_code ec;
        std::filesystem::create_directories(local, ec);
        if (access(local.c_str(), W_OK) == 0) return local;
    }
    @autoreleasepool {
        NSArray<NSString*>* dirs = NSSearchPathForDirectoriesInDomains(NSApplicationSupportDirectory, NSUserDomainMask, YES);
        NSString* base = dirs.count > 0 ? dirs[0] : NSTemporaryDirectory();
        std::string d = std::string([base UTF8String]) + "/NetView/data";
        std::error_code ec;
        std::filesystem::create_directories(d, ec);
        return d;
    }
}

static std::string LaunchAgentPath() {
    const char* home = getenv("HOME");
    return std::string(home ? home : "/tmp") + "/Library/LaunchAgents/dev.pouya.netview.plist";
}

bool SetAutoStart(bool enabled) {
    std::string p = LaunchAgentPath();
    if (!enabled) {
        std::error_code ec;
        std::filesystem::remove(p, ec);
        return true;
    }
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(p).parent_path(), ec);
    std::ofstream out(p);
    if (!out.is_open()) return false;
    out << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        << "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
        << "<plist version=\"1.0\">\n<dict>\n"
        << "  <key>Label</key><string>dev.pouya.netview</string>\n"
        << "  <key>ProgramArguments</key><array><string>" << GetExePath() << "</string><string>--startup</string></array>\n"
        << "  <key>RunAtLoad</key><true/>\n"
        << "</dict>\n</plist>\n";
    return true;
}

bool IsAutoStartEnabled() { return std::filesystem::exists(LaunchAgentPath()); }

std::string HttpGetHttps(const std::string& url) {
    @autoreleasepool {
        NSURL* nsUrl = [NSURL URLWithString:[NSString stringWithUTF8String:url.c_str()]];
        if (!nsUrl) return "";
        NSMutableURLRequest* req = [NSMutableURLRequest requestWithURL:nsUrl
                                                           cachePolicy:NSURLRequestReloadIgnoringLocalCacheData
                                                       timeoutInterval:6.0];
        [req setValue:@"NetView/0.0.6" forHTTPHeaderField:@"User-Agent"];
        __block NSData* respData = nil;
        dispatch_semaphore_t sem = dispatch_semaphore_create(0);
        NSURLSessionDataTask* task = [[NSURLSession sharedSession] dataTaskWithRequest:req
            completionHandler:^(NSData* data, NSURLResponse* response, NSError* error) {
                if (!error && data && [(NSHTTPURLResponse*)response statusCode] < 400) respData = data;
                dispatch_semaphore_signal(sem);
            }];
        [task resume];
        dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 6 * NSEC_PER_SEC));
        if (!respData || respData.length == 0) return "";
        return std::string(static_cast<const char*>(respData.bytes), respData.length);
    }
}

void OpenUrl(const std::string& url) {
    @autoreleasepool {
        NSURL* u = [NSURL URLWithString:[NSString stringWithUTF8String:url.c_str()]];
        if (u) [[NSWorkspace sharedWorkspace] openURL:u];
    }
}

void OpenFolder(const std::string& path) {
    @autoreleasepool {
        NSURL* u = [NSURL fileURLWithPath:[NSString stringWithUTF8String:path.c_str()]];
        if (u) [[NSWorkspace sharedWorkspace] openURL:u];
    }
}

MacMonitor::MacMonitor() = default;
MacMonitor::~MacMonitor() { Stop(); }

void MacMonitor::Start(nv::cross::NetStore* store) {
    m_store = store;
    m_running = true;
    m_pollThread = std::thread(&MacMonitor::PollLoop, this);
}

void MacMonitor::Stop() {
    if (!m_running.exchange(false)) return;
    if (m_pollThread.joinable()) m_pollThread.join();
}

static void ReadSysctlIfTotals(uint64_t& outRx, uint64_t& outTx) {
    outRx = outTx = 0;
    int mib[6] = {CTL_NET, PF_ROUTE, 0, 0, NET_RT_IFLIST2, 0};
    size_t len = 0;
    if (sysctl(mib, 6, nullptr, &len, nullptr, 0) < 0 || len == 0) return;
    std::vector<char> buf(len);
    if (sysctl(mib, 6, buf.data(), &len, nullptr, 0) < 0) return;

    char* next = buf.data();
    char* lim = buf.data() + len;
    while (next < lim) {
        auto* ifm = reinterpret_cast<struct if_msghdr*>(next);
        next += ifm->ifm_msglen;
        if (ifm->ifm_type == RTM_IFINFO2) {
            auto* if2 = reinterpret_cast<struct if_msghdr2*>(ifm);
            char ifName[IF_NAMESIZE]{};
            if (if_indextoname(if2->ifm_index, ifName)) {
                if (std::strncmp(ifName, "lo", 2) == 0) continue;
                if (!(if2->ifm_flags & IFF_UP)) continue;
                outRx += if2->ifm_data.ifi_ibytes;
                outTx += if2->ifm_data.ifi_obytes;
            }
        }
    }
}

static std::string GetMacLanIp(std::string& outAdapter) {
    struct ifaddrs* ifa = nullptr;
    std::string ip;
    if (getifaddrs(&ifa) == 0 && ifa) {
        for (auto* p = ifa; p; p = p->ifa_next) {
            if (!p->ifa_addr || p->ifa_addr->sa_family != AF_INET) continue;
            if (p->ifa_flags & IFF_LOOPBACK) continue;
            if (!(p->ifa_flags & IFF_UP)) continue;
            char buf[INET_ADDRSTRLEN]{};
            auto* sa = reinterpret_cast<struct sockaddr_in*>(p->ifa_addr);
            inet_ntop(AF_INET, &sa->sin_addr, buf, sizeof(buf));
            if (ip.empty() || std::strncmp(p->ifa_name, "en", 2) == 0) {
                ip = buf;
                outAdapter = p->ifa_name;
                if (std::strncmp(p->ifa_name, "en0", 3) == 0) break;
            }
        }
        freeifaddrs(ifa);
    }
    return ip;
}

void MacMonitor::PollLoop() {
    while (m_running.load()) {
        std::this_thread::sleep_for(std::chrono::seconds(1));
        if (!m_running.load()) break;

        uint64_t rxTot = 0, txTot = 0;
        ReadSysctlIfTotals(rxTot, txTot);
        uint64_t rxDelta = 0, txDelta = 0;
        if (m_havePrevIf) {
            if (rxTot >= m_prevIfRx) rxDelta = rxTot - m_prevIfRx;
            if (txTot >= m_prevIfTx) txDelta = txTot - m_prevIfTx;
        }
        m_havePrevIf = true; m_prevIfRx = rxTot; m_prevIfTx = txTot;

        std::string adapter;
        std::string ip = GetMacLanIp(adapter);

        nv::cross::SystemSample sample;
        sample.rxSpeed = rxDelta;
        sample.txSpeed = txDelta;
        sample.adapterName = adapter;
        sample.localIp = ip;
        sample.hasInternet = !ip.empty();
        sample.exactPerApp = true; // nettop tracks exact XNU kernel per-app bytes without kext
        sample.isAdmin = IsRootNow();

        // Read per-process cumulative traffic via macOS native nettop -P -L 1
        FILE* fp = popen("/usr/bin/nettop -P -L 1 -n -J bytes_in,bytes_out 2>/dev/null", "r");
        if (fp) {
            char lineBuf[1024];
            bool header = true;
            std::unordered_map<std::string, std::pair<uint64_t, uint64_t>> curTotals;
            std::unordered_map<std::string, nv::cross::SystemSample::AppSample> byExe;
            while (fgets(lineBuf, sizeof(lineBuf), fp)) {
                if (header) { header = false; continue; }
                std::string line(lineBuf);
                std::istringstream iss(line);
                std::string procTok, inS, outS;
                if (!std::getline(iss, procTok, ',')) continue;
                std::getline(iss, inS, ',');
                std::getline(iss, outS, ',');
                if (procTok.empty()) continue;

                auto dotPos = procTok.rfind('.');
                std::string name = (dotPos != std::string::npos) ? procTok.substr(0, dotPos) : procTok;
                uint32_t pid = (dotPos != std::string::npos) ? static_cast<uint32_t>(std::strtoul(procTok.substr(dotPos + 1).c_str(), nullptr, 10)) : 0;
                uint64_t curIn = std::strtoull(inS.c_str(), nullptr, 10);
                uint64_t curOut = std::strtoull(outS.c_str(), nullptr, 10);
                curTotals[procTok] = {curIn, curOut};

                uint64_t dIn = 0, dOut = 0;
                auto prevIt = m_prevProcBytes.find(procTok);
                if (prevIt != m_prevProcBytes.end()) {
                    if (curIn >= prevIt->second.first) dIn = curIn - prevIt->second.first;
                    if (curOut >= prevIt->second.second) dOut = curOut - prevIt->second.second;
                }
                std::string key = nv::cross::ToLowerAscii(name);
                auto& app = byExe[key];
                app.pid = pid;
                app.exeKey = key;
                app.displayName = name;
                if (pid > 0 && app.exePath.empty()) {
                    char pbuf[PROC_PIDPATHINFO_MAXSIZE]{};
                    if (proc_pidpath(static_cast<int>(pid), pbuf, sizeof(pbuf)) > 0) app.exePath = pbuf;
                }
                app.activeConns += 1;
                app.rxDelta += dIn;
                app.txDelta += dOut;
                app.rxSpeed += dIn;
                app.txSpeed += dOut;
            }
            pclose(fp);
            m_prevProcBytes.swap(curTotals);
            for (auto& kv : byExe) sample.apps.push_back(std::move(kv.second));
        }

        if (m_store) m_store->IngestSample(sample);
    }
}

void MacMonitor::ApplyFirewallRules(const std::unordered_map<std::string, nv::cross::AppRule>& rules,
                                    bool /*hotspotMode*/, bool systemCutoff) {
    @autoreleasepool {
        std::string script;
        if (systemCutoff) {
            script += "printf 'block drop all\\n' | /sbin/pfctl -a com.netview -f - && /sbin/pfctl -e 2>/dev/null; ";
        } else {
            script += "/sbin/pfctl -a com.netview -F all 2>/dev/null; ";
        }
        for (const auto& kv : rules) {
            if (!kv.second.exePath.empty()) {
                script += "/usr/libexec/ApplicationFirewall/socketfilterfw ";
                script += (kv.second.blocked ? "--add '" : "--unblockapp '");
                script += kv.second.exePath + "' ";
                if (kv.second.blocked) script += "--blockapp '" + kv.second.exePath + "' ";
                script += "2>/dev/null; ";
            }
        }
        if (!script.empty()) {
            NSString* cmd = [NSString stringWithFormat:@"osascript -e 'do shell script \"%s\" with administrator privileges' >/dev/null 2>&1 &",
                                      script.c_str()];
            std::ignore = system([cmd UTF8String]);
        }
    }
}

} // namespace nv::mac_os
