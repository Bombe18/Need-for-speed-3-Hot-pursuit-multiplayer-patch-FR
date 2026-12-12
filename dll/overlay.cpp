// Fenetre "Parties en ligne" affichee par-dessus l'ecran "Participer" du jeu.
// - Le jeu garde le focus clavier. Un crochet clavier bas niveau intercepte
//   Haut/Bas tant que la liste est visible.
// - Choisir une partie ecrit son adresse directement dans la zone de saisie
//   du jeu : il suffit d'appuyer sur Entree (le bouton OK du jeu).
#include "common.h"
#include <stdio.h>

// Adresses dans NFS3.EXE (version francaise 1998, image de base 0x400000)
static volatile int*  const DIALOGUE   = (int*)0x558b14;   // 0 aucun, 1 Session TCP, 3 Participer
static volatile int*  const SAISIE_LEN = (int*)0x558b50;
static volatile int*  const SAISIE_MAX = (int*)0x558b54;
static char*          const SAISIE     = (char*)0x558b58;
static const int DLG_PARTICIPER = 3;

static CRITICAL_SECTION g_lock;
static std::vector<Partie> g_parties;
static int g_sel = -1;
static bool g_chargement = true, g_erreur = false;
static volatile bool g_visible;
static HWND g_wnd;
static HHOOK g_hook;
static DWORD g_pid;
static bool g_versionOk;
static std::string g_choix;
static ULONGLONG g_derniereListe;

static bool VersionReconnue()
{
    // Constante du port TCP 1030 (0x406) aux adresses connues de cette version
    __try {
        return *(unsigned short*)0x49e70d == 0x406 || *(unsigned short*)0x49e70c == 0x406 ||
               *(unsigned short*)0x49ea0a == 0x406 || *(unsigned short*)0x49ea09 == 0x406;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

static int DialogueActuel()
{
    __try { return *DIALOGUE; } __except (EXCEPTION_EXECUTE_HANDLER) { return -1; }
}

static void EcrireSaisie(const std::string& s)
{
    __try {
        int max = *SAISIE_MAX;
        if (max <= 0 || max > 64) max = 29;
        int n = (int)s.size() < max ? (int)s.size() : max;
        memset(SAISIE, 0, max + 1);
        memcpy(SAISIE, s.c_str(), n);
        *SAISIE_LEN = n;
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}

std::string OverlayChoix()
{
    EnterCriticalSection(&g_lock);
    std::string c = g_choix;
    LeaveCriticalSection(&g_lock);
    return c;
}

bool OverlayVisible() { return g_visible; }

// ---------- fenetre du jeu ----------
static BOOL CALLBACK EnumCb(HWND h, LPARAM lp)
{
    DWORD pid; GetWindowThreadProcessId(h, &pid);
    if (pid == g_pid && IsWindowVisible(h) && h != g_wnd) {
        RECT r; GetWindowRect(h, &r);
        HWND* best = (HWND*)lp;
        RECT b = {0};
        if (*best) GetWindowRect(*best, &b);
        if ((r.right - r.left) * (r.bottom - r.top) > (b.right - b.left) * (b.bottom - b.top)) *best = h;
    }
    return TRUE;
}
static HWND FenetreJeu() { HWND h = NULL; EnumWindows(EnumCb, (LPARAM)&h); return h; }

// ---------- dessin ----------
static HFONT Police(int h, int poids, bool italique, const char* nom)
{
    return CreateFontA(-h, 0, 0, 0, poids, italique, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, nom);
}

static std::wstring Wide(const std::string& s)
{
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, NULL, 0);
    std::wstring w(n ? n - 1 : 0, L'\0');
    if (n) MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &w[0], n);
    return w;
}

static void Pilule(HDC dc, RECT r, COLORREF fond, COLORREF bord)
{
    HBRUSH b = CreateSolidBrush(fond);
    HPEN p = CreatePen(PS_SOLID, 2, bord);
    HGDIOBJ ob = SelectObject(dc, b), op = SelectObject(dc, p);
    int h = r.bottom - r.top;
    RoundRect(dc, r.left, r.top, r.right, r.bottom, h, h);
    SelectObject(dc, ob); SelectObject(dc, op);
    DeleteObject(b); DeleteObject(p);
}

static void Dessiner(HWND w)
{
    RECT rc; GetClientRect(w, &rc);
    int W = rc.right, H = rc.bottom;
    HDC wdc = GetDC(w);
    HDC dc = CreateCompatibleDC(wdc);
    HBITMAP bmp = CreateCompatibleBitmap(wdc, W, H);
    HGDIOBJ obmp = SelectObject(dc, bmp);
    double k = H / 300.0;   // echelle

    // fond bleu nuit + cadre cyan, comme les boites de dialogue du jeu
    HBRUSH fond = CreateSolidBrush(RGB(6, 10, 40));
    FillRect(dc, &rc, fond); DeleteObject(fond);
    HPEN cadre = CreatePen(PS_SOLID, (int)(2 * k) | 1, RGB(70, 140, 255));
    HGDIOBJ op = SelectObject(dc, cadre); HGDIOBJ ob = SelectObject(dc, GetStockObject(NULL_BRUSH));
    Rectangle(dc, 1, 1, W - 1, H - 1);
    SelectObject(dc, op); SelectObject(dc, ob); DeleteObject(cadre);
    SetBkMode(dc, TRANSPARENT);

    HFONT ft = Police((int)(30 * k), FW_HEAVY, true, "Arial Black");
    HFONT fi = Police((int)(19 * k), FW_BOLD, true, "Arial");
    HFONT fp = Police((int)(14 * k), FW_NORMAL, true, "Arial");

    SelectObject(dc, ft);
    SetTextColor(dc, RGB(255, 255, 255));
    RECT t = { (int)(18 * k), (int)(8 * k), W, (int)(48 * k) };
    DrawTextW(dc, L"PARTIES EN LIGNE", -1, &t, DT_LEFT | DT_SINGLELINE | DT_VCENTER);
    // trait orange sous le titre
    HPEN orange = CreatePen(PS_SOLID, (int)(2 * k) | 1, RGB(255, 140, 0));
    op = SelectObject(dc, orange);
    MoveToEx(dc, (int)(18 * k), (int)(50 * k), NULL); LineTo(dc, W - (int)(18 * k), (int)(50 * k));
    SelectObject(dc, op); DeleteObject(orange);

    EnterCriticalSection(&g_lock);
    std::vector<Partie> ps = g_parties;
    int sel = g_sel; bool charg = g_chargement, err = g_erreur;
    LeaveCriticalSection(&g_lock);

    int y = (int)(60 * k), lh = (int)(30 * k);
    SelectObject(dc, fi);
    if (ps.empty()) {
        SetTextColor(dc, RGB(150, 170, 220));
        RECT r = { (int)(24 * k), y, W - (int)(24 * k), y + lh * 2 };
        DrawTextW(dc, charg ? L"Recherche des parties..." : err ? L"Liste indisponible (pas d'Internet ?)" :
                  L"Aucune partie ouverte pour l'instant.", -1, &r, DT_LEFT | DT_SINGLELINE | DT_VCENTER);
    } else {
        int maxl = 6;
        int debut = sel >= maxl ? sel - maxl + 1 : 0;
        for (int i = debut; i < (int)ps.size() && i < debut + maxl; i++) {
            RECT r = { (int)(18 * k), y, W - (int)(18 * k), y + lh - (int)(4 * k) };
            if (i == sel) Pilule(dc, r, RGB(250, 220, 40), RGB(255, 255, 160));
            else Pilule(dc, r, RGB(20, 30, 80), RGB(90, 110, 200));
            SetTextColor(dc, i == sel ? RGB(10, 10, 40) : RGB(235, 240, 255));
            RECT tn = { r.left + (int)(16 * k), r.top, r.right - (int)(150 * k), r.bottom };
            DrawTextW(dc, Wide(ps[i].nom).c_str(), -1, &tn, DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
            RECT ti = { r.right - (int)(160 * k), r.top, r.right - (int)(14 * k), r.bottom };
            SelectObject(dc, fp);
            DrawTextA(dc, ps[i].ip.c_str(), -1, &ti, DT_RIGHT | DT_SINGLELINE | DT_VCENTER);
            SelectObject(dc, fi);
            y += lh;
        }
    }

    SelectObject(dc, fp);
    SetTextColor(dc, RGB(150, 170, 220));
    RECT b = { (int)(18 * k), H - (int)(30 * k), W - (int)(18 * k), H - (int)(6 * k) };
    DrawTextW(dc, ps.empty() ? L"Pour héberger : Retour, puis Créer."
                             : L"↑ ↓ choisir une partie     Entrée : rejoindre     Échap : annuler",
              -1, &b, DT_CENTER | DT_SINGLELINE | DT_VCENTER);

    BitBlt(wdc, 0, 0, W, H, dc, 0, 0, SRCCOPY);
    SelectObject(dc, obmp);
    DeleteObject(bmp); DeleteDC(dc); ReleaseDC(w, wdc);
    DeleteObject(ft); DeleteObject(fi); DeleteObject(fp);
}

static LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM wp, LPARAM lp)
{
    switch (m) {
    case WM_PAINT: { PAINTSTRUCT ps; BeginPaint(h, &ps); EndPaint(h, &ps); Dessiner(h); return 0; }
    case WM_ERASEBKGND: return 1;
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_NCHITTEST: return HTTRANSPARENT;
    }
    return DefWindowProcA(h, m, wp, lp);
}

// ---------- clavier ----------
static void Choisir(int sel)
{
    EnterCriticalSection(&g_lock);
    if (g_parties.empty()) { LeaveCriticalSection(&g_lock); return; }
    int n = (int)g_parties.size();
    g_sel = (sel % n + n) % n;
    g_choix = g_parties[g_sel].ip;
    std::string ip = g_choix;
    LeaveCriticalSection(&g_lock);
    EcrireSaisie(ip);
    InvalidateRect(g_wnd, NULL, FALSE);
}

static LRESULT CALLBACK ClavierLL(int code, WPARAM wp, LPARAM lp)
{
    if (code == HC_ACTION && g_visible) {
        KBDLLHOOKSTRUCT* k = (KBDLLHOOKSTRUCT*)lp;
        bool bas = wp == WM_KEYDOWN || wp == WM_SYSKEYDOWN;
        bool fg = false;
        DWORD pid = 0; GetWindowThreadProcessId(GetForegroundWindow(), &pid); fg = pid == g_pid;
        EnterCriticalSection(&g_lock);
        bool vide = g_parties.empty(); int sel = g_sel;
        LeaveCriticalSection(&g_lock);
        if (fg && !vide && (k->vkCode == VK_UP || k->vkCode == VK_DOWN)) {
            if (bas) Choisir(sel < 0 ? 0 : sel + (k->vkCode == VK_DOWN ? 1 : -1));
            return 1;   // le jeu ne voit pas Haut/Bas pendant que la liste est ouverte
        }
    }
    return CallNextHookEx(g_hook, code, wp, lp);
}

// ---------- liste (fil separe pour ne jamais bloquer) ----------
static DWORD WINAPI ListeThread(LPVOID)
{
    for (;;) {
        if (g_visible && GetTickCount64() - g_derniereListe > 5000) {
            g_derniereListe = GetTickCount64();
            std::vector<Partie> ps;
            bool ok = ListerParties(ps);
            EnterCriticalSection(&g_lock);
            std::string choisi = g_sel >= 0 && g_sel < (int)g_parties.size() ? g_parties[g_sel].id : "";
            if (ok) g_parties = ps;
            g_erreur = !ok; g_chargement = false;
            g_sel = -1;
            for (int i = 0; i < (int)g_parties.size(); i++) if (g_parties[i].id == choisi) g_sel = i;
            if (g_sel < 0) g_choix.clear();
            LeaveCriticalSection(&g_lock);
            if (g_wnd) InvalidateRect(g_wnd, NULL, FALSE);
        }
        Sleep(200);
    }
}

static void Placer(HWND jeu)
{
    RECT r; GetClientRect(jeu, &r);
    POINT o = { 0, 0 }; ClientToScreen(jeu, &o);
    int W = r.right, H = r.bottom;
    // zone 4:3 du jeu (cnc-ddraw garde les proportions)
    int gw = W, gh = H;
    if (W * 3 > H * 4) gw = H * 4 / 3; else gh = W * 3 / 4;
    int gx = o.x + (W - gw) / 2, gy = o.y + (H - gh) / 2;
    // sous la boite "Participer" (qui va de ~33 % a ~68 % de la hauteur)
    int w = gw * 56 / 100, h = gh * 28 / 100;
    int x = gx + gw * 37 / 100 + gw * 6 / 100 - w / 2 + gw * 6 / 100;
    int y = gy + gh * 70 / 100;
    if (x + w > gx + gw) x = gx + gw - w;
    SetWindowPos(g_wnd, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

static DWORD WINAPI OverlayThread(LPVOID)
{
    WNDCLASSA wc = {0};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.lpszClassName = "NFS3EnLigneListe";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClassA(&wc);
    g_wnd = CreateWindowExA(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT,
                            wc.lpszClassName, "Parties en ligne", WS_POPUP, 0, 0, 400, 200, NULL, NULL, wc.hInstance, NULL);
    SetLayeredWindowAttributes(g_wnd, 0, 235, LWA_ALPHA);
    g_hook = SetWindowsHookExA(WH_KEYBOARD_LL, ClavierLL, GetModuleHandleA(NULL), 0);
    Log("Liste en jeu prete (hook clavier %s)", g_hook ? "OK" : "echec");
    CreateThread(NULL, 0, ListeThread, NULL, 0, NULL);
    SetTimer(g_wnd, 1, 100, NULL);

    int dernier = -2;
    MSG m;
    while (GetMessageA(&m, NULL, 0, 0) > 0) {
        if (m.message == WM_TIMER && m.hwnd == g_wnd) {
            int d = DialogueActuel();
            if (d != dernier) { Log("Dialogue du jeu : %d", d); dernier = d; }
            HWND jeu = FenetreJeu();
            DWORD pid = 0; GetWindowThreadProcessId(GetForegroundWindow(), &pid);
            bool montrer = d == DLG_PARTICIPER && jeu && (pid == g_pid);
            if (montrer && !g_visible) {
                EnterCriticalSection(&g_lock);
                g_sel = -1; g_choix.clear(); g_chargement = g_parties.empty();
                LeaveCriticalSection(&g_lock);
                g_derniereListe = 0;
                g_visible = true;
                Placer(jeu);
                InvalidateRect(g_wnd, NULL, FALSE);
            } else if (!montrer && g_visible) {
                g_visible = false;
                ShowWindow(g_wnd, SW_HIDE);
            } else if (montrer) {
                Placer(jeu);
            }
            continue;
        }
        TranslateMessage(&m);
        DispatchMessageA(&m);
    }
    return 0;
}

void OverlayDemarrer()
{
    InitializeCriticalSection(&g_lock);
    g_pid = GetCurrentProcessId();
    g_versionOk = VersionReconnue();
    if (!g_versionOk) { Log("Version de NFS3.EXE non reconnue : liste en jeu desactivee"); return; }
    CreateThread(NULL, 0, OverlayThread, NULL, 0, NULL);
}

void OverlayMontrer(bool) {}
