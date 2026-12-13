// Interface multijoueur en jeu.
//
// 1) Ecran "Connexions" du jeu (IPX / TCP / Modem / Cable serie) : il est
//    recouvert par un nouvel ecran "Multijoueur en ligne" :
//      - liste des parties en ligne (Entree = rejoindre)
//      - Creer une partie
//      - IP directe
//      - Retour
//    Le choix est ensuite execute en pilotant le mode TCP d'origine du jeu
//    (touches simulees), le joueur ne voit que le nouvel ecran.
// 2) Boite "Participer" (IP directe) : petite liste des parties en dessous ;
//    Haut/Bas remplit l'adresse, Entree valide.
//
// Le jeu garde le focus clavier. Un crochet clavier bas niveau intercepte
// les touches tant que l'interface est affichee.
#include "common.h"
#include <stdio.h>
#include <dwmapi.h>

// ---- Adresses dans NFS3.EXE (version francaise 1998, image de base 0x400000) ----
static volatile int*      const DIALOGUE   = (int*)0x558b14;  // 0 aucun, 1 Session TCP, 2 Creer, 3 Participer
static volatile int*      const SAISIE_LEN = (int*)0x558b50;
static volatile int*      const SAISIE_MAX = (int*)0x558b54;
static char*              const SAISIE     = (char*)0x558b58;
static volatile unsigned* const ECRAN      = (unsigned*)0x559230;  // ecran courant du menu
static volatile int*      const CURSEUR_X  = (int*)0x55923c;  // curseur du menu (il se place sur l'element qui a le focus)
static volatile int*      const CURSEUR_Y  = (int*)0x559240;
static const unsigned ECRAN_CONNEXIONS = 0x60413C;
static const int TCP_X = 100, TCP_Y = 254;   // bouton "Reseau (TCP)" en coordonnees 640x480
static const int DLG_SESSION = 1, DLG_PARTICIPER = 3;
static const ULONG_PTR MARQUE = 0x4E465333;   // touches simulees par nous ("NFS3")

enum Mode { CACHE, ECRAN_MENU, LISTE_PARTICIPER };

static CRITICAL_SECTION g_lock;
static std::vector<Partie> g_parties;
static int g_sel = -1;                 // ECRAN_MENU : index dans [parties..., Creer, IP, Retour]
static bool g_chargement = true, g_erreur = false;
static volatile Mode g_mode = CACHE;
static volatile bool g_occupe;         // une action est en cours (touches simulees)
static std::wstring g_statut;
static HWND g_wnd;
static HHOOK g_hook;
static DWORD g_pid;
static std::string g_choix;
static volatile ULONGLONG g_derniereListe;
static bool g_aBouge;                  // le joueur a deja deplace la selection

// ---------- lecture/ecriture memoire du jeu ----------
static int Lire(volatile int* p) { __try { return *p; } __except (EXCEPTION_EXECUTE_HANDLER) { return -1; } }
static unsigned LireU(volatile unsigned* p) { __try { return *p; } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; } }

static bool VersionReconnue()
{
    __try {
        return *(unsigned short*)0x49e70d == 0x406 || *(unsigned short*)0x49e70c == 0x406 ||
               *(unsigned short*)0x49ea0a == 0x406 || *(unsigned short*)0x49ea09 == 0x406;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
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
bool OverlayVisible() { return g_mode != CACHE; }
void OverlayMontrer(bool) {}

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
static bool JeuAuPremierPlan() { DWORD pid = 0; GetWindowThreadProcessId(GetForegroundWindow(), &pid); return pid == g_pid; }

// ---------- touches simulees ----------
static void Touche(WORD scan, bool etendue)
{
    INPUT in[1] = {};
    in[0].type = INPUT_KEYBOARD;
    in[0].ki.wScan = scan;
    in[0].ki.wVk = (WORD)MapVirtualKeyA(scan | (etendue ? 0xE000 : 0), MAPVK_VSC_TO_VK_EX);
    in[0].ki.dwFlags = etendue ? KEYEVENTF_EXTENDEDKEY : 0;
    in[0].ki.dwExtraInfo = MARQUE;
    UINT r1 = SendInput(1, in, sizeof(INPUT));
    if (r1 != 1) Log("SendInput echec %lu", GetLastError());
    Sleep(120);
    in[0].ki.dwFlags |= KEYEVENTF_KEYUP;
    SendInput(1, in, sizeof(INPUT));
    Sleep(250);
}
static void Entree() { Touche(0x1C, false); }
static void Bas()    { Touche(0x50, true); }
static void Haut()   { Touche(0x48, true); }
static void Echap()  { Touche(0x01, false); }

static bool Attendre(volatile int* p, int valeur, int ms)
{
    for (int t = 0; t < ms; t += 50) { if (Lire(p) == valeur) return true; Sleep(50); }
    return false;
}

// Depuis l'ecran Connexions : ouvre la boite "Session TCP"
static bool OuvrirSessionTcp()
{
    bool surTcp = false;
    for (int i = 0; i < 8; i++) {
        surTcp = Lire(CURSEUR_X) == TCP_X && Lire(CURSEUR_Y) == TCP_Y;
        if (surTcp && i > 0) break;          // au moins un deplacement, pour que le bouton ait vraiment le focus
        if (surTcp) { Bas(); Haut(); surTcp = Lire(CURSEUR_X) == TCP_X && Lire(CURSEUR_Y) == TCP_Y; if (surTcp) break; }
        Haut();
    }
    if (!surTcp) { Log("Action : bouton TCP introuvable (%d,%d)", Lire(CURSEUR_X), Lire(CURSEUR_Y)); return false; }
    Sleep(300);
    Entree();
    if (!Attendre(DIALOGUE, DLG_SESSION, 4000)) { Log("Action : la boite Session TCP ne s'ouvre pas"); return false; }
    Sleep(700);   // laisser la boite finir de s'afficher, sinon la touche suivante est perdue
    return true;
}

enum Action { A_REJOINDRE, A_CREER, A_IP, A_RETOUR };
struct Demande { Action a; std::string ip; };

static DWORD WINAPI ActionThread(LPVOID p)
{
    Demande* d = (Demande*)p;
    Log("Action %d %s", d->a, d->ip.c_str());
    bool ok = true;
    switch (d->a) {
    case A_RETOUR:
        Echap();
        break;
    case A_CREER:
        ok = OuvrirSessionTcp();
        if (ok) { Entree(); Sleep(600); Entree(); }   // Creer, puis OK (Client/Serveur)
        break;
    case A_IP:
    case A_REJOINDRE:
        ok = OuvrirSessionTcp();
        if (ok) {
            for (int essai = 0; essai < 3; essai++) {
                Bas(); Sleep(300); Entree();        // Participer
                ok = Attendre(DIALOGUE, DLG_PARTICIPER, 3000);
                if (ok) break;
                int dlg = Lire(DIALOGUE);
                Log("Action : Participer rate (dialogue %d), nouvel essai", dlg);
                if (dlg != DLG_SESSION) break;   // la boite s'est fermee : on n'insiste pas
            }
            if (ok && d->a == A_REJOINDRE) {
                EnterCriticalSection(&g_lock); g_choix = d->ip; LeaveCriticalSection(&g_lock);
                EcrireSaisie(d->ip);
                Sleep(150);
                Entree();                           // OK
            } else if (ok) EcrireSaisie("");
        }
        break;
    }
    if (!ok) {
        EnterCriticalSection(&g_lock); g_statut = L"Le jeu n'a pas rÃƒÂ©pondu, rÃƒÂ©essaie."; LeaveCriticalSection(&g_lock);
    }
    Sleep(500);
    g_occupe = false;
    if (g_wnd) InvalidateRect(g_wnd, NULL, FALSE);
    delete d;
    return 0;
}

static void Lancer(Action a, const std::string& ip = "")
{
    if (g_occupe) return;
    g_occupe = true;
    EnterCriticalSection(&g_lock);
    g_statut = a == A_REJOINDRE ? L"Connexion ÃƒÂ  la partie..." : a == A_CREER ? L"CrÃƒÂ©ation de la partie..." : L"";
    LeaveCriticalSection(&g_lock);
    InvalidateRect(g_wnd, NULL, FALSE);
    Demande* d = new Demande; d->a = a; d->ip = ip;
    CloseHandle(CreateThread(NULL, 0, ActionThread, d, 0, NULL));
}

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
static void Ligne(HDC dc, int x1, int y1, int x2, int y2, int ep, COLORREF c)
{
    HPEN p = CreatePen(PS_SOLID, ep, c);
    HGDIOBJ op = SelectObject(dc, p);
    MoveToEx(dc, x1, y1, NULL); LineTo(dc, x2, y2);
    SelectObject(dc, op); DeleteObject(p);
}
static void Texte(HDC dc, const std::wstring& s, RECT r, UINT fl, COLORREF c)
{
    SetTextColor(dc, c);
    DrawTextW(dc, s.c_str(), -1, &r, fl | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
}

static const COLORREF JAUNE = RGB(250, 220, 40), BLANC = RGB(235, 240, 255), GRIS = RGB(150, 170, 220),
                      BLEU = RGB(20, 30, 80), BORD = RGB(90, 110, 200), NUIT = RGB(6, 10, 40);

static void DessinerListeParticiper(HDC dc, int W, int H, const std::vector<Partie>& ps, int sel, bool charg, bool err)
{
    double k = H / 300.0;
    HFONT ft = Police((int)(30 * k), FW_HEAVY, true, "Arial Black");
    HFONT fi = Police((int)(19 * k), FW_BOLD, true, "Arial");
    HFONT fp = Police((int)(14 * k), FW_NORMAL, true, "Arial");
    SelectObject(dc, ft);
    RECT t = { (int)(18 * k), (int)(8 * k), W, (int)(48 * k) };
    Texte(dc, L"PARTIES EN LIGNE", t, DT_LEFT, RGB(255, 255, 255));
    Ligne(dc, (int)(18 * k), (int)(50 * k), W - (int)(18 * k), (int)(50 * k), (int)(2 * k) | 1, RGB(255, 140, 0));
    int y = (int)(60 * k), lh = (int)(30 * k);
    SelectObject(dc, fi);
    if (ps.empty()) {
        RECT r = { (int)(24 * k), y, W - (int)(24 * k), y + lh };
        Texte(dc, charg ? L"Recherche des parties..." : err ? L"Liste indisponible (pas d'Internet ?)" : L"Aucune partie ouverte pour l'instant.", r, DT_LEFT, GRIS);
    } else {
        int debut = sel >= 6 ? sel - 5 : 0;
        for (int i = debut; i < (int)ps.size() && i < debut + 6; i++) {
            RECT r = { (int)(18 * k), y, W - (int)(18 * k), y + lh - (int)(4 * k) };
            Pilule(dc, r, i == sel ? JAUNE : BLEU, i == sel ? RGB(255, 255, 160) : BORD);
            COLORREF c = i == sel ? RGB(10, 10, 40) : BLANC;
            RECT tn = { r.left + (int)(16 * k), r.top, r.right - (int)(150 * k), r.bottom };
            Texte(dc, Wide(ps[i].nom), tn, DT_LEFT, c);
            SelectObject(dc, fp);
            RECT ti = { r.right - (int)(160 * k), r.top, r.right - (int)(14 * k), r.bottom };
            Texte(dc, Wide(ps[i].ip), ti, DT_RIGHT, c);
            SelectObject(dc, fi);
            y += lh;
        }
    }
    SelectObject(dc, fp);
    RECT b = { (int)(18 * k), H - (int)(30 * k), W - (int)(18 * k), H - (int)(6 * k) };
    Texte(dc, ps.empty() ? L"Tape une adresse IP puis EntrÃƒÂ©e." : L"Ã¢â€ â€˜ Ã¢â€ â€œ choisir une partie     EntrÃƒÂ©e : rejoindre     Ãƒâ€°chap : annuler", b, DT_CENTER, GRIS);
    DeleteObject(ft); DeleteObject(fi); DeleteObject(fp);
}

static void DessinerEcran(HDC dc, int W, int H, const std::vector<Partie>& ps, int sel, bool charg, bool err, const std::wstring& statut)
{
    double k = H / 480.0;   // l'ecran fait ~480 "pixels du jeu" de haut
    HFONT ft = Police((int)(34 * k), FW_HEAVY, true, "Arial Black");
    HFONT fs = Police((int)(20 * k), FW_HEAVY, true, "Arial Black");
    HFONT fi = Police((int)(17 * k), FW_BOLD, true, "Arial");
    HFONT fp = Police((int)(13 * k), FW_NORMAL, true, "Arial");
    int n = (int)ps.size();

    // titre
    SelectObject(dc, ft);
    RECT t = { (int)(24 * k), (int)(10 * k), W, (int)(56 * k) };
    Texte(dc, L"MULTIJOUEUR EN LIGNE", t, DT_LEFT, RGB(255, 255, 255));
    Ligne(dc, (int)(24 * k), (int)(60 * k), W - (int)(24 * k), (int)(60 * k), (int)(3 * k) | 1, RGB(255, 140, 0));

    // colonne de gauche : actions
    const wchar_t* noms[3] = { L"CrÃƒÂ©er une partie", L"IP directe...", L"Retour" };
    const wchar_t* aides[3] = { L"Tu hÃƒÂ©berges : ta partie apparaÃƒÂ®t chez les autres.",
                                L"Rejoindre en tapant une adresse IP.", L"Revenir au menu prÃƒÂ©cÃƒÂ©dent." };
    int bx = (int)(24 * k), bw = (int)(190 * k), bh = (int)(30 * k);
    int ys[3] = { (int)(100 * k), (int)(145 * k), H - (int)(60 * k) };
    SelectObject(dc, fi);
    for (int i = 0; i < 3; i++) {
        bool f = sel == n + i;
        RECT r = { bx, ys[i], bx + bw, ys[i] + bh };
        Pilule(dc, r, f ? JAUNE : BLEU, f ? RGB(255, 255, 160) : BORD);
        RECT tr = { r.left + (int)(14 * k), r.top, r.right - (int)(8 * k), r.bottom };
        Texte(dc, noms[i], tr, DT_LEFT, f ? RGB(10, 10, 40) : BLANC);
    }

    // panneau de droite : parties
    int px = (int)(240 * k), py = (int)(80 * k), pw = W - px - (int)(24 * k), ph = H - py - (int)(70 * k);
    HBRUSH pb = CreateSolidBrush(RGB(10, 16, 56));
    RECT pr = { px, py, px + pw, py + ph };
    FillRect(dc, &pr, pb); DeleteObject(pb);
    HPEN cp = CreatePen(PS_SOLID, (int)(2 * k) | 1, RGB(70, 140, 255));
    HGDIOBJ op = SelectObject(dc, cp), ob = SelectObject(dc, GetStockObject(NULL_BRUSH));
    Rectangle(dc, px, py, px + pw, py + ph);
    SelectObject(dc, op); SelectObject(dc, ob); DeleteObject(cp);

    SelectObject(dc, fs);
    RECT th = { px + (int)(14 * k), py + (int)(6 * k), px + pw, py + (int)(36 * k) };
    Texte(dc, L"PARTIES EN LIGNE", th, DT_LEFT, RGB(255, 255, 255));
    SelectObject(dc, fp);
    RECT tc1 = { px + (int)(20 * k), py + (int)(36 * k), px + pw - (int)(140 * k), py + (int)(54 * k) };
    Texte(dc, L"HÃƒÂ´te", tc1, DT_LEFT, GRIS);
    RECT tc2 = { px + pw - (int)(150 * k), py + (int)(36 * k), px + pw - (int)(20 * k), py + (int)(54 * k) };
    Texte(dc, L"Adresse", tc2, DT_RIGHT, GRIS);

    int y = py + (int)(58 * k), lh = (int)(30 * k);
    int maxl = (ph - (int)(66 * k)) / lh;
    if (maxl < 1) maxl = 1;
    SelectObject(dc, fi);
    if (n == 0) {
        RECT r = { px + (int)(20 * k), y, px + pw - (int)(20 * k), y + lh * 2 };
        Texte(dc, charg ? L"Recherche des parties..." : err ? L"Liste indisponible (pas d'Internet ?)"
                        : L"Aucune partie ouverte. CrÃƒÂ©e la tienne !", r, DT_LEFT, GRIS);
    } else {
        int debut = (sel >= 0 && sel < n && sel >= maxl) ? sel - maxl + 1 : 0;
        for (int i = debut; i < n && i < debut + maxl; i++) {
            bool f = i == sel;
            RECT r = { px + (int)(10 * k), y, px + pw - (int)(10 * k), y + lh - (int)(4 * k) };
            Pilule(dc, r, f ? JAUNE : BLEU, f ? RGB(255, 255, 160) : BORD);
            COLORREF c = f ? RGB(10, 10, 40) : BLANC;
            RECT tn = { r.left + (int)(14 * k), r.top, r.right - (int)(150 * k), r.bottom };
            Texte(dc, Wide(ps[i].nom), tn, DT_LEFT, c);
            SelectObject(dc, fp);
            RECT ti = { r.right - (int)(150 * k), r.top, r.right - (int)(14 * k), r.bottom };
            Texte(dc, Wide(ps[i].ip), ti, DT_RIGHT, c);
            SelectObject(dc, fi);
            y += lh;
        }
    }

    // barre du bas : aide ou statut
    SelectObject(dc, fp);
    RECT bb = { px, H - (int)(56 * k), px + pw, H - (int)(30 * k) };
    std::wstring aide;
    if (!statut.empty()) aide = statut;
    else if (sel >= 0 && sel < n) aide = L"EntrÃƒÂ©e : rejoindre la partie de " + Wide(ps[sel].nom);
    else if (sel >= n && sel < n + 3) aide = aides[sel - n];
    Texte(dc, aide, bb, DT_LEFT, statut.empty() ? GRIS : JAUNE);
    RECT bb2 = { px, H - (int)(30 * k), px + pw, H - (int)(8 * k) };
    Texte(dc, L"Ã¢â€ â€˜ Ã¢â€ â€œ choisir     EntrÃƒÂ©e : valider     Ãƒâ€°chap : retour", bb2, DT_LEFT, GRIS);

    DeleteObject(ft); DeleteObject(fs); DeleteObject(fi); DeleteObject(fp);
}

static void Dessiner(HWND w)
{
    RECT rc; GetClientRect(w, &rc);
    int W = rc.right, H = rc.bottom;
    if (W <= 0 || H <= 0) return;
    HDC wdc = GetDC(w);
    HDC dc = CreateCompatibleDC(wdc);
    HBITMAP bmp = CreateCompatibleBitmap(wdc, W, H);
    HGDIOBJ obmp = SelectObject(dc, bmp);
    HBRUSH fond = CreateSolidBrush(NUIT);
    FillRect(dc, &rc, fond); DeleteObject(fond);
    double k = H / 300.0;
    HPEN cadre = CreatePen(PS_SOLID, (int)(2 * k) | 1, RGB(70, 140, 255));
    HGDIOBJ op = SelectObject(dc, cadre), ob = SelectObject(dc, GetStockObject(NULL_BRUSH));
    Rectangle(dc, 1, 1, W - 1, H - 1);
    SelectObject(dc, op); SelectObject(dc, ob); DeleteObject(cadre);
    SetBkMode(dc, TRANSPARENT);

    EnterCriticalSection(&g_lock);
    std::vector<Partie> ps = g_parties;
    int sel = g_sel; bool charg = g_chargement, err = g_erreur;
    std::wstring statut = g_statut;
    LeaveCriticalSection(&g_lock);

    if (g_mode == ECRAN_MENU) DessinerEcran(dc, W, H, ps, sel, charg, err, statut);
    else DessinerListeParticiper(dc, W, H, ps, sel, charg, err);

    BitBlt(wdc, 0, 0, W, H, dc, 0, 0, SRCCOPY);
    SelectObject(dc, obmp);
    DeleteObject(bmp); DeleteDC(dc); ReleaseDC(w, wdc);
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
static void ChoisirParticiper(int sel)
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

static void ToucheEcran(DWORD vk)
{
    EnterCriticalSection(&g_lock);
    int n = (int)g_parties.size(), total = n + 3;
    if (g_sel < 0 || g_sel >= total) g_sel = n > 0 ? 0 : n;
    int sel = g_sel;
    std::string ip = sel < n ? g_parties[sel].ip : "";
    if (vk == VK_UP || vk == VK_DOWN) g_aBouge = true;
    if (vk == VK_UP) g_sel = (sel - 1 + total) % total;
    if (vk == VK_DOWN) g_sel = (sel + 1) % total;
    g_statut.clear();
    LeaveCriticalSection(&g_lock);
    if (vk == VK_RETURN) {
        if (sel < n) Lancer(A_REJOINDRE, ip);
        else if (sel == n) Lancer(A_CREER);
        else if (sel == n + 1) Lancer(A_IP);
        else Lancer(A_RETOUR);
    } else if (vk == VK_ESCAPE) Lancer(A_RETOUR);
    InvalidateRect(g_wnd, NULL, FALSE);
}

static LRESULT CALLBACK ClavierLL(int code, WPARAM wp, LPARAM lp)
{
    if (code == HC_ACTION && g_mode != CACHE) {
        KBDLLHOOKSTRUCT* k = (KBDLLHOOKSTRUCT*)lp;
        if (k->dwExtraInfo != MARQUE && JeuAuPremierPlan()) {
            bool bas = wp == WM_KEYDOWN || wp == WM_SYSKEYDOWN;
            DWORD vk = k->vkCode;
            // On laisse toujours passer les relachements : sinon le jeu croit une touche
            // encore enfoncee (ex. Entree qui a ouvert l'ecran) et ignore les appuis suivants.
            if (!bas) return CallNextHookEx(g_hook, code, wp, lp);
            if (g_mode == ECRAN_MENU) {
                // Tout le clavier va a notre ecran (sauf Alt+Tab et compagnie)
                if (vk == VK_TAB || vk == VK_LWIN || vk == VK_RWIN || vk == VK_MENU || vk == VK_LMENU || vk == VK_RMENU)
                    return CallNextHookEx(g_hook, code, wp, lp);
                if (bas && !g_occupe && (vk == VK_UP || vk == VK_DOWN || vk == VK_RETURN || vk == VK_ESCAPE)) ToucheEcran(vk);
                return 1;
            }
            if (g_mode == LISTE_PARTICIPER) {
                EnterCriticalSection(&g_lock);
                bool vide = g_parties.empty(); int sel = g_sel;
                LeaveCriticalSection(&g_lock);
                if (!vide && (vk == VK_UP || vk == VK_DOWN)) {
                    if (bas) ChoisirParticiper(sel < 0 ? 0 : sel + (vk == VK_DOWN ? 1 : -1));
                    return 1;
                }
            }
        }
    }
    return CallNextHookEx(g_hook, code, wp, lp);
}

// ---------- voitures cachees ----------
// La fonction 0x439c10 du jeu dit si une voiture bonus est encore verrouillee
// (El Nino, Mercedes CLK-GTR, Jaguar XJR-15, Diablo SV et El Nino de police), d'apres le
// masque [0x6fd2a8] que posent les codes de triche. On la modifie en memoire pour qu'elle
// reponde toujours "deverrouillee" : rien n'est ecrit dans NFS3.EXE ni dans la sauvegarde.
//   0x439c14  test byte ptr [eax+0x380], 1   ; voiture bonus ?
//   0x439c1b  jne 0x439c22                   ; 75 05  -> 90 90 : on ne regarde plus le masque
//   0x439c1d  xor eax, eax / ret             ; 0 = disponible
static void DebloquerVoitures()
{
    unsigned char* p = (unsigned char*)0x439c1b;
    __try {
        if (p[-7] != 0xF6 || p[0] != 0x75 || p[1] != 0x05) { Log("Voitures cachees : code inattendu, rien change"); return; }
        DWORD old;
        if (VirtualProtect(p, 2, PAGE_EXECUTE_READWRITE, &old)) {
            p[0] = 0x90; p[1] = 0x90;
            VirtualProtect(p, 2, old, &old);
            FlushInstructionCache(GetCurrentProcess(), p, 2);
            Log("Voitures cachees debloquees (policiers compris)");
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    // Circuit cache Empire City : au chargement des reglages, le jeu lit "Empire City gagne" ([0x6fd2ac])
    // en 0x44c2af (mov edi,[0x6fd2ac]) ; on le remplace par mov edi,1 ; nop. La sauvegarde n'est pas modifiee.
    unsigned char* q = (unsigned char*)0x44c2af;
    static const unsigned char avant[6] = { 0x8B, 0x3D, 0xAC, 0xD2, 0x6F, 0x00 };
    static const unsigned char apres[6] = { 0xBF, 0x01, 0x00, 0x00, 0x00, 0x90 };
    __try {
        if (memcmp(q, avant, 6) != 0) { Log("Empire City : code inattendu, rien change"); return; }
        DWORD old;
        if (VirtualProtect(q, 6, PAGE_EXECUTE_READWRITE, &old)) {
            memcpy(q, apres, 6);
            VirtualProtect(q, 6, old, &old);
            FlushInstructionCache(GetCurrentProcess(), q, 6);
            Log("Circuit cache Empire City debloque");
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
static int g_debugVoitures = -1;
static void JournalVoitures()
{
    static int fait;
    if (fait || !g_debugVoitures) return;
    __try {
        int n = *(int*)0x5f3cc8;
        if (n <= 0) return;
        fait = 1;
        for (int i = 0; i < 0x32; i++) {
            unsigned char* p = *(unsigned char**)(0x5f3c00 + 4 * i);
            if (!p) continue;
            char nom[48] = {}; memcpy(nom, p, 40); for (char& ch : nom) if (ch && (ch < 32 || ch > 126)) ch = 46;
            Log("voiture %d serie=%d f380=%x f384=%x f388=%x f3a0=%x nom=%s", i, *(int*)(p + 0x31c), *(int*)(p + 0x380), *(int*)(p + 0x384), *(int*)(p + 0x388), p[0x3a0], nom);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}

// ---------- liste (fil separe pour ne jamais bloquer) ----------
static DWORD WINAPI ListeThread(LPVOID)
{
    for (;;) {
        if (g_mode != CACHE && GetTickCount64() - g_derniereListe > 5000) {
            g_derniereListe = GetTickCount64();
            std::vector<Partie> ps;
            bool ok = ListerParties(ps);
            EnterCriticalSection(&g_lock);
            int nAvant = (int)g_parties.size();
            std::string choisi = g_sel >= 0 && g_sel < nAvant ? g_parties[g_sel].id : "";
            int horsListe = g_sel >= nAvant ? g_sel - nAvant : -1;   // Creer / IP / Retour
            if (ok) g_parties = ps;
            g_erreur = !ok; g_chargement = false;
            int n = (int)g_parties.size();
            int nouveau = -1;
            for (int i = 0; i < n; i++) if (g_parties[i].id == choisi) nouveau = i;
            if (g_mode == ECRAN_MENU) {
                if (nouveau >= 0) g_sel = nouveau;
                else if (horsListe >= 0 && (g_aBouge || n == 0)) g_sel = n + horsListe;
                else g_sel = n > 0 ? 0 : n;
            } else {
                g_sel = nouveau;
                if (g_sel < 0) g_choix.clear();
            }
            LeaveCriticalSection(&g_lock);
            if (g_wnd) InvalidateRect(g_wnd, NULL, FALSE);
        }
        if (g_debugVoitures < 0) g_debugVoitures = GetPrivateProfileIntA("nfs3online", "debug_voitures", 0, (DossierJeu() + "\\nfs3online.ini").c_str());
        JournalVoitures();
        Sleep(200);
    }
}

static void ZoneJeu(HWND jeu, int& gx, int& gy, int& gw, int& gh)
{
    // cnc-ddraw fait croire au jeu (et a nous) que la fenetre fait 640x480 :
    // on demande la vraie taille a DWM.
    RECT r = {0};
    if (FAILED(DwmGetWindowAttribute(jeu, DWMWA_EXTENDED_FRAME_BOUNDS, &r, sizeof r)) || r.right <= r.left) {
        MONITORINFO mi = { sizeof mi };
        GetMonitorInfoA(MonitorFromWindow(jeu, MONITOR_DEFAULTTONEAREST), &mi);
        r = mi.rcMonitor;
    }
    POINT o = { r.left, r.top };
    int W = r.right - r.left, H = r.bottom - r.top;
    gw = W; gh = H;
    if (W * 3 > H * 4) gw = H * 4 / 3; else gh = W * 3 / 4;   // zone 4:3 (cnc-ddraw garde les proportions)
    gx = o.x + (W - gw) / 2; gy = o.y + (H - gh) / 2;
}

static void Placer(HWND jeu)
{
    int gx, gy, gw, gh;
    ZoneJeu(jeu, gx, gy, gw, gh);
    int x, y, w, h;
    if (g_mode == ECRAN_MENU) {
        // tout l'ecran sous le titre "CONNEXIONS" du jeu
        x = gx; w = gw;
        y = gy + gh * 17 / 100; h = gh * 81 / 100;
    } else {
        // sous la boite "Participer"
        w = gw * 56 / 100; h = gh * 28 / 100;
        x = gx + (gw - w) / 2 + gw * 6 / 100;
        y = gy + gh * 70 / 100;
        if (x + w > gx + gw) x = gx + gw - w;
    }
    RECT cur; GetWindowRect(g_wnd, &cur);
    if (!IsWindowVisible(g_wnd) || cur.left != x || cur.top != y || cur.right - cur.left != w || cur.bottom - cur.top != h) {
        SetWindowPos(g_wnd, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        InvalidateRect(g_wnd, NULL, FALSE);
    } else SetWindowPos(g_wnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE);
}

static Mode ModeVoulu()
{
    if (!JeuAuPremierPlan()) return CACHE;
    int d = Lire(DIALOGUE);
    unsigned e = LireU(ECRAN);
    if (e == ECRAN_CONNEXIONS) {
        if (g_occupe && GetPrivateProfileIntA("nfs3online", "debug", 0, (DossierJeu() + "\\nfs3online.ini").c_str()) == 1) return CACHE;
        if (g_occupe && g_mode == ECRAN_MENU) return ECRAN_MENU;   // on garde l'ecran pendant l'action
        if (d == 0) return ECRAN_MENU;
        if (d == DLG_PARTICIPER) return LISTE_PARTICIPER;
    }
    return CACHE;
}

static DWORD WINAPI OverlayThread(LPVOID)
{
    // Le jeu n'est pas "DPI aware" : sans ca, Windows nous donne des coordonnees reduites.
    typedef DPI_AWARENESS_CONTEXT (WINAPI* t_dpi)(DPI_AWARENESS_CONTEXT);
    t_dpi setDpi = (t_dpi)GetProcAddress(GetModuleHandleA("user32.dll"), "SetThreadDpiAwarenessContext");
    if (setDpi) setDpi(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    WNDCLASSA wc = {0};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.lpszClassName = "NFS3EnLigneInterface";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClassA(&wc);
    g_wnd = CreateWindowExA(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT,
                            wc.lpszClassName, "NFS3 En ligne", WS_POPUP, 0, 0, 400, 200, NULL, NULL, wc.hInstance, NULL);
    SetLayeredWindowAttributes(g_wnd, 0, 250, LWA_ALPHA);
    g_hook = SetWindowsHookExA(WH_KEYBOARD_LL, ClavierLL, GetModuleHandleA(NULL), 0);
    Log("Interface en jeu prete (hook clavier %s)", g_hook ? "OK" : "echec");
    CreateThread(NULL, 0, ListeThread, NULL, 0, NULL);
    SetTimer(g_wnd, 1, 50, NULL);

    int dernierD = -2; unsigned dernierE = 1;
    MSG m;
    while (GetMessageA(&m, NULL, 0, 0) > 0) {
        if (m.message == WM_TIMER && m.hwnd == g_wnd) {
            int d = Lire(DIALOGUE); unsigned e = LireU(ECRAN);
            if (d != dernierD || e != dernierE) { Log("Jeu : ecran %08x, dialogue %d", e, d); dernierD = d; dernierE = e; }
            Mode voulu = ModeVoulu();
            HWND jeu = FenetreJeu();
            if (!jeu) voulu = CACHE;
            if (voulu != g_mode) {
                Mode avant = g_mode;
                EnterCriticalSection(&g_lock);
                if (voulu == ECRAN_MENU) { int n = (int)g_parties.size(); g_sel = n > 0 ? 0 : n; g_statut.clear(); g_aBouge = false; }
                if (voulu == LISTE_PARTICIPER && avant != LISTE_PARTICIPER) { g_sel = -1; g_choix.clear(); }
                g_chargement = g_parties.empty();
                LeaveCriticalSection(&g_lock);
                g_mode = voulu;
                if (voulu == CACHE) ShowWindow(g_wnd, SW_HIDE);
                else { g_derniereListe = 0; Placer(jeu); }
            } else if (voulu != CACHE) {
                if (g_occupe && GetPrivateProfileIntA("nfs3online", "debug", 0, (DossierJeu() + "\\nfs3online.ini").c_str()) == 2) ShowWindow(g_wnd, SW_HIDE);
                else Placer(jeu);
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
    if (!VersionReconnue()) { Log("Version de NFS3.EXE non reconnue : interface en jeu desactivee"); return; }
    PreparerDossierJeu();
    if (g_cfg.hd) Patch1080p();
    GraphismesMax();
    if (g_cfg.bonus) { CreerVoituresPolice(); DebloquerVoitures(); }   // tout de suite : le jeu construit ses listes de voitures au demarrage
    CreateThread(NULL, 0, OverlayThread, NULL, 0, NULL);
}
