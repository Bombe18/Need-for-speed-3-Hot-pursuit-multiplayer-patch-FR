// Ce que l'installateur faisait, fait par la DLL elle-meme au lancement du jeu, pour qu'il suffise
// de deposer les fichiers dans le dossier du jeu :
//  - 1080p : les 3 filtres du menu des resolutions (4/3 seulement, 4 Mo de memoire video) sont
//    retires en memoire. NFS3.EXE n'est pas modifie. (ini : hd=0 pour ne pas le faire)
//  - 4 voitures de police de la circulation (codes go17 a go20) fabriquees une seule fois a partir
//    des fichiers du jeu, dans GAMEDATA\CARMODEL\PCVI, PMIT, PFRD, PRRV (ini : voitures_cachees=0).
#include "common.h"
#include <stdio.h>

// ---------- 1080p en memoire ----------
static bool Remplacer(unsigned char* p, const unsigned char* avant, int n)
{
    __try {
        bool deja = true;
        for (int i = 0; i < n; i++) if (p[i] != 0x90) deja = false;
        if (deja) return true;
        if (memcmp(p, avant, n) != 0) return false;
        DWORD old;
        if (!VirtualProtect(p, n, PAGE_EXECUTE_READWRITE, &old)) return false;
        memset(p, 0x90, n);
        VirtualProtect(p, n, old, &old);
        FlushInstructionCache(GetCurrentProcess(), p, n);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

void Patch1080p()
{
    static const unsigned char a1[] = { 0x0F, 0x85, 0x65, 0x00, 0x00, 0x00 }, a2[] = { 0x7C, 0x31 }, a3[] = { 0x75, 0x47 };
    bool ok = Remplacer((unsigned char*)0x4BEDF8, a1, 6) && Remplacer((unsigned char*)0x4BEE30, a2, 2) && Remplacer((unsigned char*)0x4BEEE6, a3, 2);
    Log(ok ? "1080p : resolutions larges debloquees" : "1080p : code inattendu, rien change");
}

// ---------- archives VIV ("BIGF", nombres en gros-boutiste) ----------
typedef std::vector<unsigned char> Octets;
struct Entree { std::string nom; Octets d; };

static bool LireFichier(const std::string& f, Octets& o)
{
    FILE* fp = fopen(f.c_str(), "rb");
    if (!fp) return false;
    fseek(fp, 0, SEEK_END); long n = ftell(fp); fseek(fp, 0, SEEK_SET);
    o.resize(n > 0 ? n : 0);
    bool ok = n > 0 && fread(o.data(), 1, n, fp) == (size_t)n;
    fclose(fp);
    return ok;
}
static bool EcrireFichier(const std::string& f, const Octets& o)
{
    FILE* fp = fopen(f.c_str(), "wb");
    if (!fp) return false;
    bool ok = fwrite(o.data(), 1, o.size(), fp) == o.size();
    return fclose(fp) == 0 && ok;
}
static unsigned Be(const Octets& b, size_t o) { return (b[o] << 24) | (b[o + 1] << 16) | (b[o + 2] << 8) | b[o + 3]; }
static void Be(Octets& b, unsigned v) { b.push_back(v >> 24); b.push_back(v >> 16); b.push_back(v >> 8); b.push_back(v); }

static bool LireViv(const Octets& b, std::vector<Entree>& l)
{
    if (b.size() < 16 || memcmp(b.data(), "BIGF", 4) != 0) return false;
    unsigned n = Be(b, 8); size_t o = 16;
    for (unsigned i = 0; i < n; i++) {
        if (o + 9 > b.size()) return false;
        unsigned off = Be(b, o), t = Be(b, o + 4); o += 8;
        size_t e = o; while (e < b.size() && b[e]) e++;
        if (e >= b.size() || (size_t)off + t > b.size()) return false;
        Entree x; x.nom.assign((const char*)&b[o], e - o); o = e + 1;
        x.d.assign(b.begin() + off, b.begin() + off + t);
        l.push_back(x);
    }
    return true;
}
static Octets EcrireViv(const std::vector<Entree>& l)
{
    unsigned tete = 16;
    for (auto& x : l) tete += 8 + (unsigned)x.nom.size() + 1;
    tete = (tete + 3) & ~3u;
    std::vector<unsigned> offs; unsigned pos = tete;
    for (auto& x : l) { offs.push_back(pos); pos = (pos + (unsigned)x.d.size() + 3) & ~3u; }
    Octets s; s.insert(s.end(), { 'B', 'I', 'G', 'F' });
    Be(s, offs.back() + (unsigned)l.back().d.size()); Be(s, (unsigned)l.size()); Be(s, tete);
    for (size_t i = 0; i < l.size(); i++) { Be(s, offs[i]); Be(s, (unsigned)l[i].d.size()); s.insert(s.end(), l[i].nom.begin(), l[i].nom.end()); s.push_back(0); }
    for (size_t i = 0; i < l.size(); i++) { s.resize(offs[i], 0); s.insert(s.end(), l[i].d.begin(), l[i].d.end()); }
    return s;
}
static const Entree* Trouver(const std::vector<Entree>& l, const char* nom)
{
    for (auto& x : l) if (_stricmp(x.nom.c_str(), nom) == 0) return &x;
    return nullptr;
}

// ---------- fabrication des voitures ----------
struct Modele { const char *source, *dossier, *id, *marque, *nom; int serie; };
static const Modele MODELES[] = {
    { "0000", "PCVI", "Pcvi", "Ford",       "Crown Victoria", 40 },
    { "0002", "PMIT", "Pmit", "Mitsubishi", "Eclipse",        41 },
    { "0003", "PFRD", "Pfrd", "Ford",       "Taurus",         42 },
    { "0004", "PRRV", "Prrv", "Land Rover", "Range Rover",    43 },
};

// carp.txt : la 2e ligne est le numero de serie
static Octets Serie(const Octets& carp, int serie)
{
    std::string s(carp.begin(), carp.end());
    size_t a = s.find('\n'), b = a == std::string::npos ? a : s.find('\n', a + 1);
    if (b == std::string::npos) return carp;
    std::string fin = (b > 0 && s[b - 1] == '\r') ? "\r" : "";
    std::string r = s.substr(0, a + 1) + std::to_string(serie) + fin + s.substr(b);
    return Octets(r.begin(), r.end());
}

// fedata : 0x2F octets d'en-tete (identifiant, drapeau police, numero de serie a 0x18), puis la table des textes
static Octets Fiche(const Octets& fe, const Modele& m)
{
    const size_t TABLE = 0x2F;
    if (fe.size() < TABLE + 4) return fe;
    unsigned debut; memcpy(&debut, &fe[TABLE], 4);
    if (debut <= TABLE || debut > fe.size()) return fe;
    size_t n = (debut - TABLE) / 4;
    std::vector<std::string> t;
    for (size_t i = 0; i < n; i++) {
        unsigned o; memcpy(&o, &fe[TABLE + 4 * i], 4);
        std::string x; while (o < fe.size() && fe[o]) x += (char)fe[o++];
        t.push_back(x);
    }
    if (n > 2) { t[0] = m.marque; t[1] = m.nom; t[2] = std::string(m.nom) + " Police"; }
    if (n > 10) t[10] = m.marque;
    Octets r(fe.begin(), fe.begin() + TABLE);
    memcpy(&r[0], m.id, 4);
    memset(&r[0x18], 0, 16);
    memcpy(&r[0x18], &m.serie, 4);
    unsigned pos = debut;
    for (auto& x : t) { r.insert(r.end(), (unsigned char*)&pos, (unsigned char*)&pos + 4); pos += (unsigned)x.size() + 1; }
    for (auto& x : t) { r.insert(r.end(), x.begin(), x.end()); r.push_back(0); }
    return r;
}

void CreerVoituresPolice()
{
    std::string cm = DossierJeu() + "\\GAMEDATA\\CARMODEL\\";
    Octets b; std::vector<Entree> vcop;
    if (!LireFichier(cm + "VCOP\\CAR.VIV", b) || !LireViv(b, vcop)) { Log("Voitures de police : VCOP introuvable"); return; }
    const Entree* carp = Trouver(vcop, "carp.txt");
    if (!carp) return;
    int faites = 0;
    for (auto& m : MODELES) {
        std::string rep = cm + m.dossier, viv = rep + "\\CAR.VIV", marque = rep + "\\nfs3enligne.txt";
        if (GetFileAttributesA(viv.c_str()) != INVALID_FILE_ATTRIBUTES) continue;              // deja la
        if (GetFileAttributesA(rep.c_str()) != INVALID_FILE_ATTRIBUTES && GetFileAttributesA(marque.c_str()) == INVALID_FILE_ATTRIBUTES) continue;
        Octets s; std::vector<Entree> tr;
        if (!LireFichier(cm + "TRAFFIC\\PURSUIT\\" + m.source + "\\CAR.VIV", s) || !LireViv(s, tr)) continue;
        const char* besoin[] = { "car.fce", "car00.tga", "car.bnk", "ocar.bnk", "scar.bnk" };
        bool ok = true; for (auto n : besoin) if (!Trouver(tr, n)) ok = false;
        if (!ok) continue;
        std::vector<Entree> out;
        // fiche technique de la Corvette de police : memes performances que les autres voitures de police
        out.push_back({ "carp.txt", Serie(carp->d, m.serie) });
        out.push_back({ "car.fce", Trouver(tr, "car.fce")->d });
        out.push_back({ "car00.tga", Trouver(tr, "car00.tga")->d });
        for (auto& x : vcop)
            if (_strnicmp(x.nom.c_str(), "fedata.", 7) == 0)
                out.push_back({ x.nom, _stricmp(x.nom.c_str(), "fedata.fsh") == 0 ? x.d : Fiche(x.d, m) });
        out.push_back({ "car.bnk", Trouver(tr, "car.bnk")->d });
        out.push_back({ "ocar.bnk", Trouver(tr, "ocar.bnk")->d });
        out.push_back({ "ocard.bnk", Trouver(tr, "ocar.bnk")->d });
        out.push_back({ "scar.bnk", Trouver(tr, "scar.bnk")->d });
        if (const Entree* d = Trouver(vcop, "dash.qfs")) out.push_back(*d);
        CreateDirectoryA(rep.c_str(), NULL);
        std::string txt = "Voiture creee par NFS3 en ligne. Supprimer ce dossier la retire.";
        if (EcrireFichier(viv, EcrireViv(out)) && EcrireFichier(marque, Octets(txt.begin(), txt.end()))) faites++;
    }
    if (faites) Log("Voitures de police de la circulation creees : %d", faites);
}
