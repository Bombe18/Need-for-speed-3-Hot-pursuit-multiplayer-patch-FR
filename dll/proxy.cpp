// Fausse wsock32.dll pour NFS3 : transmet tout a la vraie wsock32.dll de
// Windows et ajoute le multijoueur en ligne (annonce de la partie, liste,
// connexion par la liste). Le jeu lui-meme n'est pas modifie.
#include "common.h"
#include <stdio.h>
#include <stdarg.h>
#include <shlwapi.h>

static HMODULE g_real;
static CRITICAL_SECTION g_logLock;

// ---------- journal ----------
void Log(const char* fmt, ...)
{
    static FILE* f;
    EnterCriticalSection(&g_logLock);
    if (!f) {
        std::string p = DossierJeu() + "\\nfs3online.log";
        f = fopen(p.c_str(), "w");
    }
    if (f) {
        SYSTEMTIME t; GetLocalTime(&t);
        fprintf(f, "%02d:%02d:%02d.%03d ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
        va_list a; va_start(a, fmt); vfprintf(f, fmt, a); va_end(a);
        fputc('\n', f); fflush(f);
    }
    LeaveCriticalSection(&g_logLock);
}

std::string DossierJeu()
{
    char p[MAX_PATH];
    GetModuleFileNameA(NULL, p, MAX_PATH);
    char* s = strrchr(p, '\\');
    if (s) *s = 0;
    return p;
}

// ---------- reglages ----------
Reglages g_cfg;

static std::string PseudoDuJeu()
{
    // Pseudo enregistre par le jeu dans FEDATA\CONFIG\config.dat (offset 0x17BC)
    std::string p = DossierJeu() + "\\FEDATA\\CONFIG\\config.dat";
    FILE* f = fopen(p.c_str(), "rb");
    if (!f) return "";
    char buf[32] = {0};
    if (fseek(f, 0x17BC, SEEK_SET) == 0) fread(buf, 1, 31, f);
    fclose(f);
    std::string s;
    for (int i = 0; i < 31 && buf[i]; i++) if ((unsigned char)buf[i] >= 32) s += buf[i];
    return s;
}

void ChargerReglages()
{
    std::string ini = DossierJeu() + "\\nfs3online.ini";
    char buf[256];
    GetPrivateProfileStringA("nfs3online", "pseudo", "", buf, sizeof buf, ini.c_str());
    g_cfg.pseudo = buf;
    if (g_cfg.pseudo.empty()) g_cfg.pseudo = PseudoDuJeu();
    if (g_cfg.pseudo.empty()) { DWORD n = sizeof buf; if (GetUserNameA(buf, &n)) g_cfg.pseudo = buf; }
    if (g_cfg.pseudo.empty()) g_cfg.pseudo = "Joueur";
    GetPrivateProfileStringA("nfs3online", "salon", "nfs3-online-public", buf, sizeof buf, ini.c_str());
    g_cfg.salon = buf;
    g_cfg.port = GetPrivateProfileIntA("nfs3online", "port", 8080, ini.c_str());
    g_cfg.actif = GetPrivateProfileIntA("nfs3online", "actif", 1, ini.c_str()) != 0;
    g_cfg.upnp = GetPrivateProfileIntA("nfs3online", "upnp", 1, ini.c_str()) != 0;
    g_cfg.bonus = GetPrivateProfileIntA("nfs3online", "voitures_cachees", 1, ini.c_str()) != 0;
    g_cfg.hd = GetPrivateProfileIntA("nfs3online", "hd", 1, ini.c_str()) != 0;
    if (GetFileAttributesA(ini.c_str()) == INVALID_FILE_ATTRIBUTES) {
        WritePrivateProfileStringA("nfs3online", "salon", g_cfg.salon.c_str(), ini.c_str());
        WritePrivateProfileStringA("nfs3online", "pseudo", "", ini.c_str());
        WritePrivateProfileStringA("nfs3online", "actif", "1", ini.c_str());
        WritePrivateProfileStringA("nfs3online", "port", "8080", ini.c_str());
    }
}

// ---------- vraies fonctions ----------
#define REAL_LIST(X) \
    X(accept) X(bind) X(closesocket) X(connect) X(getsockname) X(htons) X(inet_addr) X(inet_ntoa) \
    X(ioctlsocket) X(listen) X(ntohs) X(recv) X(recvfrom) X(select) X(send) X(sendto) X(setsockopt) \
    X(shutdown) X(socket) X(gethostbyname) X(gethostname) X(WSAGetLastError) X(WSAStartup) \
    X(WSACleanup) X(__WSAFDIsSet)

#define DECL(n) extern "C" FARPROC r_##n = 0;
REAL_LIST(DECL)

static void ChargerVraie()
{
    char p[MAX_PATH];
    GetSystemDirectoryA(p, MAX_PATH);   // SysWOW64 pour un processus 32 bits
    strcat(p, "\\wsock32.dll");
    g_real = LoadLibraryA(p);
#define LOAD(n) r_##n = GetProcAddress(g_real, #n);
    REAL_LIST(LOAD)
}

// Fonctions simplement transmises
#define PASS(n) extern "C" __declspec(naked) void x_##n() { __asm { jmp r_##n } }
PASS(getsockname) PASS(htons) PASS(inet_ntoa) PASS(ioctlsocket)
PASS(ntohs) PASS(recv) PASS(recvfrom) PASS(select) PASS(send) PASS(sendto) PASS(setsockopt)
PASS(shutdown) PASS(socket) PASS(gethostname) PASS(WSAGetLastError) PASS(__WSAFDIsSet)

typedef int (WINAPI* t_listen)(SOCKET, int);
typedef int (WINAPI* t_bind)(SOCKET, const sockaddr*, int);
static const int PORT_JEU = 1030;   // port fixe dans NFS3.EXE, remplace par g_cfg.port (8080 par defaut)
typedef int (WINAPI* t_closesocket)(SOCKET);
typedef int (WINAPI* t_connect)(SOCKET, const sockaddr*, int);
typedef unsigned long (WINAPI* t_inet_addr)(const char*);
typedef hostent* (WINAPI* t_gethostbyname)(const char*);
typedef int (WINAPI* t_getsockname)(SOCKET, sockaddr*, int*);
typedef int (WINAPI* t_WSAStartup)(WORD, LPWSADATA);
typedef int (WINAPI* t_WSACleanup)();

static int PortDe(SOCKET s)
{
    sockaddr_in a; int n = sizeof a;
    if (((t_getsockname)r_getsockname)(s, (sockaddr*)&a, &n) != 0) return -1;
    return ntohs(a.sin_port);
}

extern "C" int WINAPI x_listen(SOCKET s, int backlog)
{
    int r = ((t_listen)r_listen)(s, backlog);
    int port = PortDe(s);
    Log("listen(sock=%u, port=%d) -> %d", (unsigned)s, port, r);
    if (r == 0 && port == g_cfg.port && g_cfg.actif) HoteDemarrer(s);
    return r;
}

extern "C" int WINAPI x_bind(SOCKET s, const sockaddr* a, int n)
{
    if (a && n >= (int)sizeof(sockaddr_in) && a->sa_family == AF_INET && g_cfg.actif) {
        sockaddr_in in = *(const sockaddr_in*)a;
        if (ntohs(in.sin_port) == PORT_JEU && g_cfg.port != PORT_JEU) {
            in.sin_port = htons((u_short)g_cfg.port);
            int r = ((t_bind)r_bind)(s, (sockaddr*)&in, sizeof in);
            Log("bind(port %d -> %d) -> %d", PORT_JEU, g_cfg.port, r);
            if (r != 0) {
                // Port deja pris (une autre copie du jeu heberge sur cette machine) : on garde
                // le port d'origine, sinon le jeu ferme la boite Session TCP.
                r = ((t_bind)r_bind)(s, a, n);
                Log("bind : 8080 occupe, repli sur %d -> %d", PORT_JEU, r);
            }
            return r;
        }
    }
    return ((t_bind)r_bind)(s, a, n);
}

extern "C" int WINAPI x_closesocket(SOCKET s)
{
    HoteArreter(s);
    return ((t_closesocket)r_closesocket)(s);
}

extern "C" int WINAPI x_connect(SOCKET s, const sockaddr* a, int n)
{
    if (a && n >= (int)sizeof(sockaddr_in) && a->sa_family == AF_INET) {
        sockaddr_in in = *(const sockaddr_in*)a;
        if (g_cfg.actif && ntohs(in.sin_port) == PORT_JEU && g_cfg.port != PORT_JEU) in.sin_port = htons((u_short)g_cfg.port);
        Log("connect(%s:%d)", inet_ntoa(in.sin_addr), ntohs(in.sin_port));
        return ((t_connect)r_connect)(s, (sockaddr*)&in, sizeof in);
    }
    return ((t_connect)r_connect)(s, a, n);
}

typedef SOCKET (WINAPI* t_accept)(SOCKET, sockaddr*, int*);
extern "C" SOCKET WINAPI x_accept(SOCKET s, sockaddr* a, int* n)
{
    SOCKET r = ((t_accept)r_accept)(s, a, n);
    if (r != INVALID_SOCKET && a && n && *n >= (int)sizeof(sockaddr_in))
        Log("accept : un joueur se connecte depuis %s:%d", inet_ntoa(((sockaddr_in*)a)->sin_addr), ntohs(((sockaddr_in*)a)->sin_port));
    else if (r == INVALID_SOCKET) { int e = WSAGetLastError(); if (e != WSAEWOULDBLOCK) Log("accept -> erreur %d", e); WSASetLastError(e); }
    return r;
}

static bool EstUneIp(const char* s)
{
    if (!s || !*s) return false;
    for (const char* p = s; *p; p++) if (!((*p >= '0' && *p <= '9') || *p == '.')) return false;
    return ((t_inet_addr)r_inet_addr)(s) != INADDR_NONE;
}

// Le texte tape dans "Participer" : une IP, un pseudo d'hote, "*" ou vide.
static std::string Resoudre(const char* texte)
{
    std::string t = texte ? texte : "";
    while (!t.empty() && t.back() == ' ') t.pop_back();
    std::string choix = OverlayChoix();
    if (!choix.empty() && (t.empty() || t == "*" || !EstUneIp(t.c_str()))) {
        Log("Partie choisie dans la liste : %s", choix.c_str());
        return choix;
    }
    if (EstUneIp(t.c_str()) || !g_cfg.actif) return "";
    char moi[256] = "";
    typedef int (WINAPI* t_gethostname)(char*, int);
    ((t_gethostname)r_gethostname)(moi, sizeof moi);
    if (!t.empty() && _stricmp(t.c_str(), moi) == 0) return "";   // le jeu cherche sa propre adresse
    std::vector<Partie> ps;
    if (!ListerParties(ps) || ps.empty()) return "";
    if (t.empty() || t == "*") return ps[0].ip;
    for (auto& p : ps) if (_stricmp(p.nom.c_str(), t.c_str()) == 0) return p.ip;
    for (auto& p : ps) if (StrStrIA(p.nom.c_str(), t.c_str())) return p.ip;
    return "";
}

extern "C" unsigned long WINAPI x_inet_addr(const char* cp)
{
    unsigned long r = ((t_inet_addr)r_inet_addr)(cp);
    Log("inet_addr(\"%s\") -> %08lx", cp ? cp : "(null)", r);
    if (r == INADDR_NONE && g_cfg.actif) {
        std::string ip = Resoudre(cp);
        if (!ip.empty()) { r = ((t_inet_addr)r_inet_addr)(ip.c_str()); Log("  -> %s", ip.c_str()); }
    }
    return r;
}

extern "C" hostent* WINAPI x_gethostbyname(const char* name)
{
    Log("gethostbyname(\"%s\")", name ? name : "(null)");
    if (g_cfg.actif && !EstUneIp(name)) {
        std::string ip = Resoudre(name);
        if (!ip.empty()) {
            static hostent h; static unsigned long addr; static char* liste[2]; static char nom[64];
            addr = ((t_inet_addr)r_inet_addr)(ip.c_str());
            liste[0] = (char*)&addr; liste[1] = 0;
            strncpy(nom, ip.c_str(), 63);
            h.h_name = nom; h.h_aliases = &liste[1]; h.h_addrtype = AF_INET; h.h_length = 4; h.h_addr_list = liste;
            Log("  -> %s", ip.c_str());
            return &h;
        }
    }
    return ((t_gethostbyname)r_gethostbyname)(name);
}

extern "C" int WINAPI x_WSAStartup(WORD v, LPWSADATA d)
{
    int r = ((t_WSAStartup)r_WSAStartup)(v, d);
    Log("WSAStartup(%04x) -> %d", v, r);
    return r;
}

extern "C" int WINAPI x_WSACleanup()
{
    Log("WSACleanup()");
    return ((t_WSACleanup)r_WSACleanup)();
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID)
{
    if (why == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(h);
        InitializeCriticalSection(&g_logLock);
        ChargerVraie();
        ChargerReglages();
        Log("NFS3 En ligne charge. pseudo=%s salon=%s actif=%d", g_cfg.pseudo.c_str(), g_cfg.salon.c_str(), g_cfg.actif);
        if (g_cfg.actif) OverlayDemarrer();
    }
    return TRUE;
}
