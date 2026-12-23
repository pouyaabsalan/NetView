#include "linux_sys.h"
#include <arpa/inet.h>
#include <curl/curl.h>
#include <dirent.h>
#include <ifaddrs.h>
#include <linux/if_ether.h>
#include <net/if.h>
#include <netinet/in.h>
#include <netinet/ip.h>
#include <netinet/tcp.h>
#include <netinet/udp.h>
#include <pwd.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <tuple>

namespace nv::linux_os {

std::string GetExePath() {
    char buf[4096]{};
    ssize_t n = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    return (n > 0) ? std::string(buf, n) : "netview";
}

bool IsRootNow() { return geteuid() == 0; }

std::string ResolveDataDir(bool portableMode) {
    if (portableMode) {
        std::string exeDir = std::filesystem::path(GetExePath()).parent_path().string();
        std::string local = exeDir + "/data";
        std::error_code ec;
        std::filesystem::create_directories(local, ec);
        if (access(local.c_str(), W_OK) == 0) return local;
    }
    const char* xdg = getenv("XDG_DATA_HOME");
    std::string base = (xdg && xdg[0]) ? xdg : (std::string(getenv("HOME") ? getenv("HOME") : "/tmp") + "/.local/share");
    std::string d = base + "/NetView/data";
    std::error_code ec;
    std::filesystem::create_directories(d, ec);
    return d;
}

bool SetAutoStart(bool enabled) {
    const char* cfg = getenv("XDG_CONFIG_HOME");
    std::string dir = (cfg && cfg[0]) ? cfg : (std::string(getenv("HOME") ? getenv("HOME") : "/tmp") + "/.config");
    dir += "/autostart";
    std::string file = dir + "/netview.desktop";
    if (!enabled) {
        std::error_code ec;
        std::filesystem::remove(file, ec);
        return true;
    }
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    std::ofstream out(file);
    if (!out.is_open()) return false;
    out << "[Desktop Entry]\n"
        << "Type=Application\n"
        << "Name=NetView\n"
        << "Comment=Lightweight Network Monitor\n"
        << "Exec=\"" << GetExePath() << "\" --startup\n"
        << "Icon=netview\n"
        << "Terminal=false\n"
        << "X-GNOME-Autostart-enabled=true\n";
    return true;
}

bool IsAutoStartEnabled() {
    const char* cfg = getenv("XDG_CONFIG_HOME");
    std::string dir = (cfg && cfg[0]) ? cfg : (std::string(getenv("HOME") ? getenv("HOME") : "/tmp") + "/.config");
    return std::filesystem::exists(dir + "/autostart/netview.desktop");
}

static size_t CurlWriteCb(void* ptr, size_t size, size_t nmemb, void* userdata) {
    auto* s = static_cast<std::string*>(userdata);
    s->append(static_cast<const char*>(ptr), size * nmemb);
    return size * nmemb;
}

std::string HttpGetHttps(const std::string& url) {
    CURL* curl = curl_easy_init();
    if (!curl) return "";
    std::string out;
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "NetView/0.0.6");
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 6L);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, CurlWriteCb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &out);
    CURLcode res = curl_easy_perform(curl);
    curl_easy_cleanup(curl);
    return (res == CURLE_OK) ? out : "";
}

static void SpawnDetached(const std::string& cmd, const std::string& arg) {
    if (fork() == 0) {
        setsid();
        execlp(cmd.c_str(), cmd.c_str(), arg.c_str(), nullptr);
        _exit(0);
    }
}

void OpenUrl(const std::string& url) { SpawnDetached("xdg-open", url); }
void OpenFolder(const std::string& path) { SpawnDetached("xdg-open", path); }

LinuxMonitor::LinuxMonitor() = default;
LinuxMonitor::~LinuxMonitor() { Stop(); }

void LinuxMonitor::Start(nv::cross::NetStore* store) {
    m_store = store;
    m_running = true;
    m_pollThread = std::thread(&LinuxMonitor::PollLoop, this);
    if (IsRootNow()) m_capThread = std::thread(&LinuxMonitor::CaptureLoop, this);
}

void LinuxMonitor::Stop() {
    if (!m_running.exchange(false)) return;
    if (m_pollThread.joinable()) m_pollThread.join();
    if (m_capThread.joinable()) m_capThread.join();
}

static std::string DefaultRouteIface() {
    std::ifstream in("/proc/net/route");
    std::string line;
    std::getline(in, line);
    while (std::getline(in, line)) {
        std::istringstream iss(line);
        std::string iface, dest;
        if (iss >> iface >> dest) {
            if (dest == "00000000") return iface;
        }
    }
    return "";
}

static void ReadNetDevTotals(uint64_t& outRx, uint64_t& outTx) {
    outRx = outTx = 0;
    std::ifstream in("/proc/net/dev");
    std::string line;
    std::getline(in, line);
    std::getline(in, line);
    while (std::getline(in, line)) {
        auto colon = line.find(':');
        if (colon == std::string::npos) continue;
        std::string iface = line.substr(0, colon);
        while (!iface.empty() && iface[0] == ' ') iface.erase(iface.begin());
        if (iface == "lo" || iface.rfind("docker", 0) == 0 || iface.rfind("veth", 0) == 0) continue;
        std::istringstream iss(line.substr(colon + 1));
        uint64_t rx = 0, tx = 0, skip = 0;
        if (iss >> rx >> skip >> skip >> skip >> skip >> skip >> skip >> skip >> tx) {
            outRx += rx; outTx += tx;
        }
    }
}

static std::string GetIfaceIpv4(const std::string& targetIf, std::string& fallbackIf) {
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
            if (fallbackIf.empty()) fallbackIf = p->ifa_name;
            if (targetIf.empty() || targetIf == p->ifa_name) {
                ip = buf;
                if (!targetIf.empty()) break;
            }
        }
        freeifaddrs(ifa);
    }
    return ip;
}

struct InodeSocketInfo { uint16_t localPort = 0; };

static void ParseProcNet(const char* path, std::unordered_map<uint64_t, InodeSocketInfo>& outInodes) {
    std::ifstream in(path);
    std::string line;
    std::getline(in, line);
    while (std::getline(in, line)) {
        std::istringstream iss(line);
        std::string sl, local, rem, st, txrx, tr, retr, uid, tout, inodeStr;
        if (!(iss >> sl >> local >> rem >> st >> txrx >> tr >> retr >> uid >> tout >> inodeStr)) continue;
        uint64_t inode = std::strtoull(inodeStr.c_str(), nullptr, 10);
        if (inode == 0) continue;
        auto col = local.find(':');
        if (col != std::string::npos) {
            uint16_t port = static_cast<uint16_t>(std::strtoul(local.substr(col + 1).c_str(), nullptr, 16));
            outInodes[inode] = {port};
        }
    }
}

void LinuxMonitor::CaptureLoop() {
    int sock = socket(AF_PACKET, SOCK_RAW, htons(ETH_P_IP));
    if (sock < 0) return;
    struct timeval tv{0, 250000};
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    std::vector<uint8_t> buf(4096);
    while (m_running.load()) {
        ssize_t n = recv(sock, buf.data(), buf.size(), 0);
        if (n <= 34) continue;
        auto* ip = reinterpret_cast<const struct iphdr*>(buf.data() + 14);
        if (ip->version != 4) continue;
        size_t ihl = ip->ihl * 4;
        if (static_cast<size_t>(n) < 14 + ihl + 8) continue;
        uint16_t sport = 0, dport = 0;
        if (ip->protocol == IPPROTO_TCP && static_cast<size_t>(n) >= 14 + ihl + 20) {
            auto* tcp = reinterpret_cast<const struct tcphdr*>(buf.data() + 14 + ihl);
            sport = ntohs(tcp->source); dport = ntohs(tcp->dest);
        } else if (ip->protocol == IPPROTO_UDP) {
            auto* udp = reinterpret_cast<const struct udphdr*>(buf.data() + 14 + ihl);
            sport = ntohs(udp->source); dport = ntohs(udp->dest);
        } else continue;

        std::lock_guard<std::mutex> lk(m_portMutex);
        auto itOut = m_portToPid.find(sport);
        if (itOut != m_portToPid.end()) {
            std::lock_guard<std::mutex> plk(m_pktMutex);
            m_pktDelta[itOut->second].second += static_cast<uint64_t>(n);
        } else {
            auto itIn = m_portToPid.find(dport);
            if (itIn != m_portToPid.end()) {
                std::lock_guard<std::mutex> plk(m_pktMutex);
                m_pktDelta[itIn->second].first += static_cast<uint64_t>(n);
            }
        }
    }
    close(sock);
}

void LinuxMonitor::PollLoop() {
    while (m_running.load()) {
        std::this_thread::sleep_for(std::chrono::seconds(1));
        if (!m_running.load()) break;

        uint64_t rxTot = 0, txTot = 0;
        ReadNetDevTotals(rxTot, txTot);
        uint64_t rxDelta = 0, txDelta = 0;
        if (m_havePrevIf) {
            if (rxTot >= m_prevIfRx) rxDelta = rxTot - m_prevIfRx;
            if (txTot >= m_prevIfTx) txDelta = txTot - m_prevIfTx;
        }
        m_havePrevIf = true; m_prevIfRx = rxTot; m_prevIfTx = txTot;

        std::string defIf = DefaultRouteIface(), fbIf;
        std::string ip = GetIfaceIpv4(defIf, fbIf);

        std::unordered_map<uint64_t, InodeSocketInfo> inodes;
        ParseProcNet("/proc/net/tcp", inodes);
        ParseProcNet("/proc/net/tcp6", inodes);
        ParseProcNet("/proc/net/udp", inodes);
        ParseProcNet("/proc/net/udp6", inodes);

        struct PidAgg { std::string name, exePath; int conns = 0; };
        std::unordered_map<uint32_t, PidAgg> pidMap;
        std::unordered_map<uint16_t, uint32_t> newPortToPid;

        DIR* procDir = opendir("/proc");
        if (procDir) {
            struct dirent* ent = nullptr;
            while ((ent = readdir(procDir)) != nullptr) {
                char* endp = nullptr;
                uint32_t pid = static_cast<uint32_t>(std::strtoul(ent->d_name, &endp, 10));
                if (*endp != '\0' || pid == 0) continue;
                std::string fdBase = std::string("/proc/") + ent->d_name + "/fd";
                DIR* fdDir = opendir(fdBase.c_str());
                if (!fdDir) continue;
                int conns = 0;
                struct dirent* fde = nullptr;
                while ((fde = readdir(fdDir)) != nullptr) {
                    if (fde->d_name[0] == '.') continue;
                    char linkBuf[128]{};
                    ssize_t ln = readlink((fdBase + "/" + fde->d_name).c_str(), linkBuf, sizeof(linkBuf) - 1);
                    if (ln > 8 && std::strncmp(linkBuf, "socket:[", 8) == 0) {
                        uint64_t ino = std::strtoull(linkBuf + 8, nullptr, 10);
                        auto it = inodes.find(ino);
                        if (it != inodes.end()) {
                            ++conns;
                            if (it->second.localPort > 0) newPortToPid[it->second.localPort] = pid;
                        }
                    }
                }
                closedir(fdDir);
                if (conns > 0) {
                    PidAgg pa; pa.conns = conns;
                    std::ifstream cin(std::string("/proc/") + ent->d_name + "/comm");
                    std::getline(cin, pa.name);
                    char exeBuf[1024]{};
                    ssize_t en = readlink((std::string("/proc/") + ent->d_name + "/exe").c_str(), exeBuf, sizeof(exeBuf) - 1);
                    if (en > 0) pa.exePath.assign(exeBuf, en);
                    if (pa.name.empty()) pa.name = "pid_" + std::to_string(pid);
                    pidMap[pid] = std::move(pa);
                }
            }
            closedir(procDir);
        }

        {
            std::lock_guard<std::mutex> lk(m_portMutex);
            m_portToPid.swap(newPortToPid);
        }

        std::unordered_map<uint32_t, std::pair<uint64_t, uint64_t>> pktBatch;
        {
            std::lock_guard<std::mutex> lk(m_pktMutex);
            pktBatch.swap(m_pktDelta);
        }

        nv::cross::SystemSample sample;
        sample.rxSpeed = rxDelta;
        sample.txSpeed = txDelta;
        sample.adapterName = !defIf.empty() ? defIf : fbIf;
        sample.localIp = ip;
        sample.hasInternet = !ip.empty();
        sample.isAdmin = IsRootNow();
        sample.exactPerApp = IsRootNow();

        uint64_t totalConns = 0;
        for (const auto& kv : pidMap) totalConns += kv.second.conns;

        struct ExeAgg { nv::cross::SystemSample::AppSample app; };
        std::unordered_map<std::string, ExeAgg> byExe;
        for (const auto& kv : pidMap) {
            std::string key = nv::cross::ToLowerAscii(kv.second.name);
            auto& entry = byExe[key].app;
            entry.pid = kv.first;
            entry.exeKey = key;
            entry.displayName = kv.second.name;
            entry.exePath = kv.second.exePath;
            entry.activeConns += kv.second.conns;
            if (IsRootNow()) {
                auto pt = pktBatch.find(kv.first);
                if (pt != pktBatch.end()) {
                    entry.rxDelta += pt->second.first;
                    entry.txDelta += pt->second.second;
                }
            } else if (totalConns > 0) {
                entry.rxDelta += (rxDelta * kv.second.conns) / totalConns;
                entry.txDelta += (txDelta * kv.second.conns) / totalConns;
            }
            entry.rxSpeed = entry.rxDelta;
            entry.txSpeed = entry.txDelta;
        }
        for (auto& kv : byExe) sample.apps.push_back(std::move(kv.second.app));
        if (m_store) m_store->IngestSample(sample);
    }
}

void LinuxMonitor::ApplyFirewallRules(const std::unordered_map<std::string, nv::cross::AppRule>& rules,
                                      bool hotspotMode, bool systemCutoff) {
    if (!IsRootNow()) return;
    if (systemCutoff) {
        std::ignore = system("iptables -C OUTPUT -j DROP 2>/dev/null || iptables -I OUTPUT 1 -j DROP 2>/dev/null");
    } else {
        std::ignore = system("while iptables -C OUTPUT -j DROP 2>/dev/null; do iptables -D OUTPUT -j DROP 2>/dev/null; done");
    }

    const char* cgDir = "/sys/fs/cgroup/netview_blk";
    std::error_code ec;
    std::filesystem::create_directories(cgDir, ec);
    std::ignore = system("iptables -C OUTPUT -m cgroup --path netview_blk -j DROP 2>/dev/null || iptables -I OUTPUT 1 -m cgroup --path netview_blk -j DROP 2>/dev/null");

    // Re-assign blocked PIDs (and Hotspot background daemons) to cgroup netview_blk
    DIR* procDir = opendir("/proc");
    if (!procDir) return;
    std::ofstream cgProcs("/sys/fs/cgroup/netview_blk/cgroup.procs");
    struct dirent* ent = nullptr;
    while ((ent = readdir(procDir)) != nullptr) {
        char* endp = nullptr;
        uint32_t pid = static_cast<uint32_t>(std::strtoul(ent->d_name, &endp, 10));
        if (*endp != '\0' || pid == 0) continue;
        std::ifstream cin(std::string("/proc/") + ent->d_name + "/comm");
        std::string nm; std::getline(cin, nm);
        std::string key = nv::cross::ToLowerAscii(nm);
        auto it = rules.find(key);
        bool blk = (it != rules.end() && it->second.blocked);
        bool pinned = (it != rules.end() && it->second.pinned);
        if (hotspotMode && !pinned &&
            (key == "packagekitd" || key == "unattended-upgr" || key == "snapd" || key == "apt" || key == "dnf")) {
            blk = true;
        }
        if (blk && cgProcs.is_open()) cgProcs << pid << "\n";
    }
    closedir(procDir);
}

} // namespace nv::linux_os
