// Tableau d'affichage (ntfy.sh), adresse publique, UPnP et annonce de l'hote.
#include "common.h"
#include <winhttp.h>
#include <natupnp.h>
#include <stdio.h>
#include <time.h>

// ---------- HTTP ----------
static std::wstring W(const std::string& s)
{
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, NULL, 0);
    std::wstring w(n ? n - 1 : 0, L'\0');
    if (n) MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &w[0], n);
    return w;
}

static bool Http(const wchar_t* host, const std::string& path, const char* verb, const std::string& body, std::string& out)
{
    out.clear();
    bool ok = false;
    HINTERNET s = WinHttpOpen(L"nfs3-online/1.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, NULL, NULL, 0);
    if (!s) s = WinHttpOpen(L"nfs3-online/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, NULL, NULL, 0);
    if (!s) return false;
    WinHttpSetTimeouts(s, 5000, 5000, 8000, 8000);
    HINTERNET c = WinHttpConnect(s, host, INTERNET_DEFAULT_HTTPS_PORT, 0);
    HINTERNET r = c ? WinHttpOpenRequest(c, W(verb).c_str(), W(path).c_str(), NULL, NULL, NULL, WINHTTP_FLAG_SECURE) : NULL;
    if (r) {
        const wchar_t* hdr = L"Cache: yes\r\n";
        if (WinHttpSendRequest(r, body.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : hdr, body.empty() ? 0 : (DWORD)-1L,
                               (LPVOID)(body.empty() ? NULL : body.data()), (DWORD)body.size(), (DWORD)body.size(), 0) &&
            WinHttpReceiveResponse(r, NULL)) {
            DWORD code = 0, sz = sizeof code;
            WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, NULL, &code, &sz, NULL);
            char buf[4096]; DWORD n;
            while (WinHttpReadData(r, buf, sizeof buf, &n) && n) out.append(buf, n);
            ok = code >= 200 && code < 300;
            if (!ok) Log("HTTP %s %s -> %lu", verb, path.c_str(), code);
        } else Log("HTTP %s %s : erreur %lu", verb, path.c_str(), GetLastError());
        WinHttpCloseHandle(r);
    }
    if (c) WinHttpCloseHandle(c);
    WinHttpCloseHandle(s);
    return ok;
}

static std::string UrlEsc(const std::string& s)
{
    std::string o; char b[4];
    for (unsigned char ch : s) {
        if (isalnum(ch) || ch == '-' || ch == '_' || ch == '.') o += (char)ch;
        else { sprintf(b, "%%%02X", ch); o += b; }
    }
    return o;
}

// ---------- base64 ----------
static const char* B64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static std::string B64Enc(const std::string& in)
{
    std::string o; int val = 0, bits = -6;
    for (unsigned char c : in) { val = (val << 8) + c; bits += 8; while (bits >= 0) { o += B64[(val >> bits) & 0x3F]; bits -= 6; } }
    if (bits > -6) o += B64[((val << 8) >> (bits + 8)) & 0x3F];
    while (o.size() % 4) o += '=';
    return o;
}
static std::string B64Dec(const std::string& in)
{
    std::string o; int val = 0, bits = -8;
    for (unsigned char c : in) {
        const char* p = strchr(B64, c);
        if (!p || !c) break;
        val = (val << 6) + (int)(p - B64); bits += 6;
        if (bits >= 0) { o += (char)((val >> bits) & 0xFF); bits -= 8; }
    }
    return o;
}

// ---------- JSON minimal (lignes plates de ntfy) ----------
static std::string JsonStr(const std::string& j, const char* key)
{
    std::string k = std::string("\"") + key + "\":\"";
    size_t i = j.find(k);
    if (i == std::string::npos) return "";
    i += k.size();
    std::string o;
    while (i < j.size() && j[i] != '"') {
        if (j[i] == '\\' && i + 1 < j.size()) { i++; o += j[i] == 'n' ? '\n' : j[i]; }
        else o += j[i];
        i++;
    }
    return o;
}
static long long JsonNum(const std::string& j, const char* key)
{
    std::string k = std::string("\"") + key + "\":";
    size_t i = j.find(k);
    if (i == std::string::npos) return 0;
    return _atoi64(j.c_str() + i + k.size());
}

// ---------- tableau d'affichage ----------
bool Annoncer(const std::string& id, const std::string& ip, int port, bool ouverte, const std::string& nom)
{
    char m[512];
    // 8e champ : ip locale, pour les joueurs derriere la meme box (ils ne peuvent pas joindre l'ip publique)
    _snprintf(m, sizeof m, "NFS3|1|%s|%s|%d|%s|%s|%s", id.c_str(), ip.c_str(), port, ouverte ? "ouvert" : "ferme", B64Enc(nom).c_str(), IpLocale().c_str());
    std::string out;
    return Http(L"ntfy.sh", "/" + UrlEsc(g_cfg.salon), "POST", m, out);
}

bool ListerParties(std::vector<Partie>& res)
{
    res.clear();
    std::string body;
    if (!Http(L"ntfy.sh", "/" + UrlEsc(g_cfg.salon) + "/json?poll=1&since=3m", "GET", "", body)) return false;
    static std::string maPublique;               // une fois par lancement
    if (maPublique.empty()) maPublique = IpPublique();
    std::vector<Partie> tout;
    long long maintenant = (long long)time(NULL);
    size_t pos = 0;
    while (pos < body.size()) {
        size_t e = body.find('\n', pos);
        if (e == std::string::npos) e = body.size();
        std::string line = body.substr(pos, e - pos);
        pos = e + 1;
        if (JsonStr(line, "event") != "message") continue;
        std::string msg = JsonStr(line, "message");
        long long t = JsonNum(line, "time");
        if (t > maintenant) maintenant = t;
        // NFS3|1|id|ip|port|etat|nom64
        std::vector<std::string> f; size_t a = 0;
        for (;;) { size_t b = msg.find('|', a); f.push_back(msg.substr(a, b == std::string::npos ? std::string::npos : b - a)); if (b == std::string::npos) break; a = b + 1; }
        if (f.size() < 7 || f[0] != "NFS3" || f[1] != "1") continue;
        if (inet_addr(f[3].c_str()) == INADDR_NONE) continue;
        Partie p; p.id = f[2]; p.ip = f[3]; p.port = atoi(f[4].c_str()); p.nom = B64Dec(f[6]); p.heure = t;
        if (p.nom.size() > 32) p.nom.resize(32);
        // Meme ip publique que nous = meme box : on passe par le reseau local.
        if (f.size() >= 8 && !maPublique.empty() && p.ip == maPublique && inet_addr(f[7].c_str()) != INADDR_NONE) p.ip = f[7];
        bool ouverte = f[5] == "ouvert";
        bool trouve = false;
        for (auto& q : tout) if (q.id == p.id) { trouve = true; if (q.heure <= t) { q = p; q.port = ouverte ? p.port : -1; } }
        if (!trouve) { p.port = ouverte ? p.port : -1; tout.push_back(p); }
    }
    for (auto& p : tout) if (p.port > 0 && maintenant - p.heure <= 90) res.push_back(p);
    return true;
}

std::string IpPublique()
{
    std::string out;
    if (Http(L"api.ipify.org", "/", "GET", "", out) && inet_addr(out.c_str()) != INADDR_NONE) return out;
    return "";
}

std::string IpLocale()
{
    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    sockaddr_in a = {}; a.sin_family = AF_INET; a.sin_port = htons(53); a.sin_addr.s_addr = inet_addr("8.8.8.8");
    std::string r;
    if (connect(s, (sockaddr*)&a, sizeof a) == 0) {
        sockaddr_in l; int n = sizeof l;
        if (getsockname(s, (sockaddr*)&l, &n) == 0) r = inet_ntoa(l.sin_addr);
    }
    closesocket(s);
    return r;
}

// ---------- UPnP ----------
bool UpnpOuvrir(int port, const std::string& ipLocale)
{
    bool ok = false;
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    IUPnPNAT* nat = NULL;
    if (SUCCEEDED(CoCreateInstance(__uuidof(UPnPNAT), NULL, CLSCTX_ALL, __uuidof(IUPnPNAT), (void**)&nat)) && nat) {
        IStaticPortMappingCollection* maps = NULL;
        for (int i = 0; i < 20 && !maps; i++) {
            nat->get_StaticPortMappingCollection(&maps);
            if (!maps) Sleep(500);
        }
        if (maps) {
            BSTR tcp = SysAllocString(L"TCP");
            BSTR ip = SysAllocString(W(ipLocale).c_str());
            BSTR desc = SysAllocString(L"NFS3 En ligne");
            IStaticPortMapping* m = NULL;
            HRESULT hr = maps->Add(port, tcp, port, ip, VARIANT_TRUE, desc, &m);
            ok = SUCCEEDED(hr);
            if (!ok) Log("UPnP : ajout refuse (0x%08lx)", hr);
            if (m) m->Release();
            SysFreeString(tcp); SysFreeString(ip); SysFreeString(desc);
            maps->Release();
        } else Log("UPnP : la box ne repond pas (UPnP desactive ?)");
        nat->Release();
    } else Log("UPnP : composant Windows indisponible");
    CoUninitialize();
    return ok;
}

void UpnpFermer(int port)
{
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    IUPnPNAT* nat = NULL;
    if (SUCCEEDED(CoCreateInstance(__uuidof(UPnPNAT), NULL, CLSCTX_ALL, __uuidof(IUPnPNAT), (void**)&nat)) && nat) {
        IStaticPortMappingCollection* maps = NULL;
        nat->get_StaticPortMappingCollection(&maps);
        if (maps) { BSTR tcp = SysAllocString(L"TCP"); maps->Remove(port, tcp); SysFreeString(tcp); maps->Release(); }
        nat->Release();
    }
    CoUninitialize();
}

// ---------- hote ----------
static SOCKET g_hoteSock = INVALID_SOCKET;
static HANDLE g_hoteStop, g_hoteThread;
static CRITICAL_SECTION g_hoteLock;
static bool g_hoteInit;

// Dialogue en cours dans le jeu ([0x558b14]) : 2 et 3 = on rejoint une partie (Participer)
static int DialogueJeu() { __try { return *(volatile int*)0x558b14; } __except (EXCEPTION_EXECUTE_HANDLER) { return -1; } }
static bool Rejoint() { int d = DialogueJeu(); return d == 2 || d == 3; }

static DWORD WINAPI HoteThread(LPVOID arg)
{
    HANDLE stop = (HANDLE)arg;
    // Un seul identifiant par lancement du jeu : recreer une partie remplace l'ancienne ligne
    static char id[16];
    if (!id[0]) sprintf(id, "%08lx%04x", GetTickCount() ^ GetCurrentProcessId(), rand() & 0xFFFF);
    std::string ipL = IpLocale();
    bool upnp = g_cfg.upnp && UpnpOuvrir(g_cfg.port, ipL);
    Log("Hote : ip locale %s, UPnP %s", ipL.c_str(), upnp ? "OK" : (g_cfg.upnp ? "echec (ouvrir le port a la main)" : "desactive (port deja ouvert)"));
    std::string ip = IpPublique();
    Log("Hote : ip publique %s", ip.c_str());
    std::string nom = g_cfg.pseudo;
    // Le jeu ouvre aussi son port quand on REJOINT une partie : dans ce cas, pas d'annonce
    // (sinon le joueur apparait dans la liste comme s'il avait cree une partie).
    for (int i = 0; i < 15 && !Rejoint() && DialogueJeu() == 1; i++) Sleep(100);
    if (Rejoint()) { Log("Hote : on rejoint une partie, pas d'annonce"); ip.clear(); }
    if (!ip.empty()) {
        do {
            bool ok = Annoncer(id, ip, g_cfg.port, true, nom);
            Log("Hote : annonce %s", ok ? "OK" : "ratee");
        } while (WaitForSingleObject(stop, 30000) == WAIT_TIMEOUT);
        Annoncer(id, ip, g_cfg.port, false, nom);
        Log("Hote : partie retiree de la liste");
    } else WaitForSingleObject(stop, INFINITE);
    if (upnp) UpnpFermer(g_cfg.port);
    return 0;
}

void HoteDemarrer(SOCKET s)
{
    if (!g_hoteInit) { InitializeCriticalSection(&g_hoteLock); g_hoteInit = true; }
    EnterCriticalSection(&g_hoteLock);
    if (g_hoteSock == INVALID_SOCKET) {
        g_hoteSock = s;
        g_hoteStop = CreateEventA(NULL, TRUE, FALSE, NULL);
        g_hoteThread = CreateThread(NULL, 0, HoteThread, g_hoteStop, 0, NULL);
        Log("Hote : debut de l'annonce");
    }
    LeaveCriticalSection(&g_hoteLock);
}

void HoteArreter(SOCKET s)
{
    if (!g_hoteInit) return;
    EnterCriticalSection(&g_hoteLock);
    if (g_hoteSock == s && s != INVALID_SOCKET) {
        g_hoteSock = INVALID_SOCKET;
        SetEvent(g_hoteStop);
        // On ne bloque pas le jeu : le fil termine seul (retrait + UPnP).
        CloseHandle(g_hoteThread); g_hoteThread = NULL;
        HANDLE ev = g_hoteStop; g_hoteStop = NULL;
        (void)ev; // l'evenement reste valide pour le fil, fuite negligeable
        Log("Hote : le jeu a ferme son port");
    }
    LeaveCriticalSection(&g_hoteLock);
}
