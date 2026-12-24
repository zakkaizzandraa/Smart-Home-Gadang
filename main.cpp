// ============================================================================
//  RUMAH GADANG PINTAR
//  Sistem Automasi dan Manajemen Beban Energi Rumah Pintar (Proyek PBO)
//  Prodi Teknik Komputer - Universitas Jenderal Soedirman
//
//  Backend  : C++17 murni (tanpa library luar) + web server HTTP mini (socket)
//  Frontend : web/index.html (GUI tema Minangkabau, dibuka lewat browser)
//
//  Kompilasi:
//    Linux/macOS : g++ -std=c++17 -O2 -o rumahgadang main.cpp
//    Windows     : g++ -std=c++17 -O2 -o rumahgadang.exe main.cpp -lws2_32
//    (MSVC)      : cl /std:c++17 /EHsc /O2 main.cpp
//  Jalankan dari folder yang berisi folder "web", lalu buka http://127.0.0.1:8080
// ============================================================================
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <deque>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#ifdef _WIN32
  #ifndef _WIN32_WINNT
  #define _WIN32_WINNT 0x0601
  #endif
  #include <winsock2.h>
  #include <ws2tcpip.h>
  #ifdef _MSC_VER
  #pragma comment(lib, "ws2_32.lib")
  #endif
  typedef SOCKET sock_t;
  #define CLOSESOCK closesocket
  #define SEND_FLAGS 0
#else
  #include <arpa/inet.h>
  #include <netinet/in.h>
  #include <sys/socket.h>
  #include <unistd.h>
  typedef int sock_t;
  #ifndef INVALID_SOCKET
  #define INVALID_SOCKET (-1)
  #endif
  #define CLOSESOCK close
  #ifdef MSG_NOSIGNAL
  #define SEND_FLAGS MSG_NOSIGNAL
  #else
  #define SEND_FLAGS 0
  #endif
#endif

// ----------------------------------------------------------------------------
//  Utilitas kecil (format angka, JSON, string)
// ----------------------------------------------------------------------------
static std::string fmt(double v, int prec = 1) {
    if (!std::isfinite(v)) v = 0;
    std::ostringstream os;
    os << std::fixed << std::setprecision(prec) << v;
    return os.str();
}
static std::string jesc(const std::string& s) {
    std::string o;
    for (unsigned char c : s) {
        switch (c) {
            case '"':  o += "\\\""; break;
            case '\\': o += "\\\\"; break;
            case '\n': o += "\\n";  break;
            case '\r': break;
            case '\t': o += "\\t";  break;
            default:
                if (c < 0x20) { char b[8]; std::snprintf(b, sizeof b, "\\u%04x", c); o += b; }
                else o += static_cast<char>(c);
        }
    }
    return o;
}
static std::string q(const std::string& s) { return "\"" + jesc(s) + "\""; }
static std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}
static double bulat(double v) { return std::round(v * 10.0) / 10.0; }

// ============================================================================
//  1. BebanListrik  (ABSTRACT BASE CLASS)  -- pilar: abstraksi + enkapsulasi
//     Daya nominal bersifat PRIVATE, diakses lewat getter/setter ber-validasi.
// ============================================================================
class BebanListrik {
private:
    double dayaNominal;                 // watt (private -> enkapsulasi)
protected:
    int         id;
    std::string namaPerangkat;
    int         prioritas;              // 1 = paling penting ... 5 = paling rendah
    bool        menyala;
public:
    // parameterized constructor
    BebanListrik(int id_, const std::string& nama, double daya, int prio)
        : dayaNominal(daya > 0 ? daya : 0), id(id_), namaPerangkat(nama),
          prioritas(prio < 1 ? 1 : (prio > 5 ? 5 : prio)), menyala(false) {}
    virtual ~BebanListrik() {}

    // --- getter / setter dengan validasi proteksi ---
    int                getId() const { return id; }
    const std::string& getNama() const { return namaPerangkat; }
    double             getDayaNominal() const { return dayaNominal; }
    int                getPrioritas() const { return prioritas; }
    bool               isMenyala() const { return menyala; }
    void setNama(const std::string& n) { if (!trim(n).empty()) namaPerangkat = trim(n).substr(0, 40); }
    bool setDayaNominal(double d) {
        if (d <= 0 || d > 20000) return false;
        dayaNominal = d; return true;
    }
    bool setPrioritas(int p) {
        if (p < 1 || p > 5) return false;
        prioritas = p; return true;
    }
    void nyalakan() { menyala = true; }
    void matikan()  { menyala = false; }

    // --- antarmuka abstrak (polimorfisme dinamis) ---
    virtual double      hitungDaya() const = 0;          // watt; NEGATIF untuk sumber
    virtual std::string tipe() const = 0;                // kunci kelas
    virtual std::string labelJenis() const = 0;          // nama tampilan jenis
    virtual bool        adalahSumber() const { return false; }
    virtual bool        setParameter(const std::string&, double) { return false; }
    virtual std::string detailJson() const { return ""; }
};

// ============================================================================
//  2. LampuCerdas : BebanListrik  -- pewarisan + overriding
// ============================================================================
class LampuCerdas : public BebanListrik {
    int kecerahan;                       // 0..100 %
public:
    LampuCerdas(int id_, const std::string& nama, double daya, int prio)
        : BebanListrik(id_, nama, daya, prio), kecerahan(100) {}
    ~LampuCerdas() override {}
    bool setKecerahan(int k) { if (k < 0 || k > 100) return false; kecerahan = k; return true; }
    int  getKecerahan() const { return kecerahan; }
    double hitungDaya() const override {
        return menyala ? getDayaNominal() * (0.1 + 0.9 * kecerahan / 100.0) : 0.0;
    }
    std::string tipe() const override { return "lampu"; }
    std::string labelJenis() const override { return "Lampu Cerdas"; }
    bool setParameter(const std::string& k, double v) override {
        return k == "kecerahan" ? setKecerahan(static_cast<int>(v)) : false;
    }
    std::string detailJson() const override { return ",\"kecerahan\":" + std::to_string(kecerahan); }
};

// ============================================================================
//  3. AirConditioner : BebanListrik -- validasi suhu 16..30 C
// ============================================================================
class AirConditioner : public BebanListrik {
    int suhu;                            // derajat Celcius
public:
    AirConditioner(int id_, const std::string& nama, double daya, int prio)
        : BebanListrik(id_, nama, daya, prio), suhu(24) {}
    ~AirConditioner() override {}
    bool setSuhu(int s) {                // enkapsulasi: validasi logika proteksi
        if (s < 16 || s > 30) return false;
        suhu = s; return true;
    }
    int getSuhu() const { return suhu; }
    double hitungDaya() const override {
        if (!menyala) return 0.0;
        double f = 1.0 + (24 - suhu) * 0.04;          // makin dingin makin boros
        f = std::max(0.6, std::min(1.4, f));
        return getDayaNominal() * f;
    }
    std::string tipe() const override { return "ac"; }
    std::string labelJenis() const override { return "Air Conditioner"; }
    bool setParameter(const std::string& k, double v) override {
        return k == "suhu" ? setSuhu(static_cast<int>(v)) : false;
    }
    std::string detailJson() const override { return ",\"suhu\":" + std::to_string(suhu); }
};

// ============================================================================
//  4. WaterHeater : BebanListrik
// ============================================================================
class WaterHeater : public BebanListrik {
public:
    WaterHeater(int id_, const std::string& nama, double daya, int prio)
        : BebanListrik(id_, nama, daya, prio) {}
    ~WaterHeater() override {}
    double hitungDaya() const override { return menyala ? getDayaNominal() : 0.0; }
    std::string tipe() const override { return "waterheater"; }
    std::string labelJenis() const override { return "Pemanas Air"; }
};

// ============================================================================
//  5. InverterSurya : BebanListrik  -- SUMBER ENERGI (daya bernilai NEGATIF)
// ============================================================================
class InverterSurya : public BebanListrik {
    int intensitas;                      // intensitas matahari 0..100 %
public:
    InverterSurya(int id_, const std::string& nama, double daya, int prio)
        : BebanListrik(id_, nama, daya, prio), intensitas(80) {}
    ~InverterSurya() override {}
    bool setIntensitas(int i) { if (i < 0 || i > 100) return false; intensitas = i; return true; }
    double hitungDaya() const override {
        return menyala ? -(getDayaNominal() * intensitas / 100.0) : 0.0;
    }
    bool adalahSumber() const override { return true; }
    std::string tipe() const override { return "inverter"; }
    std::string labelJenis() const override { return "Inverter Surya"; }
    bool setParameter(const std::string& k, double v) override {
        return k == "intensitas" ? setIntensitas(static_cast<int>(v)) : false;
    }
    std::string detailJson() const override { return ",\"intensitas\":" + std::to_string(intensitas); }
};

// ============================================================================
//  6. PerangkatUmum : BebanListrik -- untuk jenis perangkat buatan pengguna
//     (kulkas, rice cooker, kipas, dst) atau sumber energi lain.
// ============================================================================
class PerangkatUmum : public BebanListrik {
    std::string label;
    bool        sumber;
public:
    PerangkatUmum(int id_, const std::string& nama, double daya, int prio,
                  const std::string& label_, bool sumber_)
        : BebanListrik(id_, nama, daya, prio), label(label_), sumber(sumber_) {}
    ~PerangkatUmum() override {}
    double hitungDaya() const override {
        if (!menyala) return 0.0;
        return sumber ? -getDayaNominal() : getDayaNominal();
    }
    bool adalahSumber() const override { return sumber; }
    std::string tipe() const override { return sumber ? "sumber" : "umum"; }
    std::string labelJenis() const override { return label; }
};

// ============================================================================
//  7. PanelSirkuitRuang -- bagian dari Ruangan (KOMPOSISI)
// ============================================================================
class PanelSirkuitRuang {
    double batasDaya;                    // watt
    bool   trip;
public:
    explicit PanelSirkuitRuang(double batas) : batasDaya(batas > 0 ? batas : 1000), trip(false) {}
    ~PanelSirkuitRuang() {}
    double getBatas() const { return batasDaya; }
    bool   setBatas(double b) { if (b < 100 || b > 20000) return false; batasDaya = b; return true; }
    bool   cekOverload(double beban) { trip = beban > batasDaya; return trip; }
    bool   isTrip() const { return trip; }
};

// ============================================================================
//  8. Ruangan
//     - KOMPOSISI : memiliki PanelSirkuitRuang (dibuat & dihapus bersama Ruangan)
//     - AGREGASI  : menyimpan BebanListrik* yang hidup mandiri (bisa dipindah)
// ============================================================================
class Ruangan {
    int                         id;
    std::string                 nama;
    PanelSirkuitRuang*          panel;     // komposisi (strong ownership)
    std::vector<BebanListrik*>  daftar;    // agregasi  (weak ownership)
public:
    Ruangan(int id_, const std::string& nama_, double batasPanel)
        : id(id_), nama(nama_), panel(new PanelSirkuitRuang(batasPanel)) {}
    ~Ruangan() {
        delete panel;                      // panel ikut musnah bersama Ruangan
        panel = nullptr;                   // perangkat TIDAK dihapus (agregasi)
    }
    Ruangan(const Ruangan&) = delete;
    Ruangan& operator=(const Ruangan&) = delete;

    int  getId() const { return id; }
    const std::string& getNama() const { return nama; }
    void setNama(const std::string& n) { if (!trim(n).empty()) nama = trim(n).substr(0, 40); }
    PanelSirkuitRuang& getPanel() { return *panel; }
    const std::vector<BebanListrik*>& getDaftar() const { return daftar; }

    bool memiliki(int idB) const {
        for (auto* b : daftar) if (b->getId() == idB) return true;
        return false;
    }
    bool tambahBeban(BebanListrik* b) {
        if (!b || memiliki(b->getId())) return false;
        daftar.push_back(b); return true;
    }
    BebanListrik* lepasBeban(int idB) {
        for (auto it = daftar.begin(); it != daftar.end(); ++it)
            if ((*it)->getId() == idB) { BebanListrik* b = *it; daftar.erase(it); return b; }
        return nullptr;
    }
    // polimorfisme: iterasi BebanListrik*, tiap objek menghitung dayanya sendiri
    double hitungBebanRuang() const {
        double t = 0;
        for (auto* b : daftar) t += b->hitungDaya();
        return t;
    }
    // kandidat load shedding: perangkat beban (bukan sumber) yang menyala, prioritas terendah
    BebanListrik* cariPrioritasTerendahMenyala() const {
        BebanListrik* t = nullptr;
        for (auto* b : daftar) {
            if (b->adalahSumber() || !b->isMenyala() || b->hitungDaya() <= 0) continue;
            if (!t || b->getPrioritas() > t->getPrioritas() ||
                (b->getPrioritas() == t->getPrioritas() && b->hitungDaya() > t->hitungDaya()))
                t = b;
        }
        return t;
    }
};

// ============================================================================
//  9. TarifListrikPLN  -- dipakai SmartHomeManager lewat ASOSIASI
// ============================================================================
class TarifListrikPLN {
    std::string golongan;
    double      tarifPerKwh;             // Rupiah
public:
    TarifListrikPLN(const std::string& gol, double tarif) : golongan(gol), tarifPerKwh(tarif > 0 ? tarif : 1) {}
    ~TarifListrikPLN() {}
    const std::string& getGolongan() const { return golongan; }
    double getTarif() const { return tarifPerKwh; }
    bool   setTarif(double t) { if (t <= 0 || t > 100000) return false; tarifPerKwh = t; return true; }
    double hitungBiaya(double kwh) const { return kwh * tarifPerKwh; }
};

// ============================================================================
// 10. SmartHomeManager
//     - AGREGASI  : menyimpan Ruangan* (ruangan hidup mandiri)
//     - ASOSIASI  : memakai TarifListrikPLN lewat parameter fungsi
// ============================================================================
class SmartHomeManager {
    std::string           namaRumah;
    double                batasRumah;    // watt (kapasitas MCB utama)
    std::vector<Ruangan*> daftarRuangan; // agregasi
public:
    SmartHomeManager(const std::string& nama, double batas) : namaRumah(nama), batasRumah(batas) {}
    ~SmartHomeManager() {}               // tidak menghapus Ruangan (agregasi)

    const std::string& getNamaRumah() const { return namaRumah; }
    bool setNamaRumah(const std::string& n) {
        std::string t = trim(n);
        if (t.empty() || t.size() > 60) return false;
        namaRumah = t; return true;
    }
    double getBatasRumah() const { return batasRumah; }
    bool setBatasRumah(double b) { if (b < 300 || b > 50000) return false; batasRumah = b; return true; }
    const std::vector<Ruangan*>& getRuangan() const { return daftarRuangan; }

    void tambahRuangan(Ruangan* r) { if (r) daftarRuangan.push_back(r); }
    Ruangan* lepasRuangan(int idR) {
        for (auto it = daftarRuangan.begin(); it != daftarRuangan.end(); ++it)
            if ((*it)->getId() == idR) { Ruangan* r = *it; daftarRuangan.erase(it); return r; }
        return nullptr;
    }
    Ruangan* cariRuangan(int idR) const {
        for (auto* r : daftarRuangan) if (r->getId() == idR) return r;
        return nullptr;
    }
    Ruangan* ruangPemilik(int idB) const {
        for (auto* r : daftarRuangan) if (r->memiliki(idB)) return r;
        return nullptr;
    }
    // mutasi perangkat antar ruang (tujuan nullptr = dilepas dari semua ruang)
    bool pindahkanPerangkat(BebanListrik* b, Ruangan* tujuan) {
        if (!b) return false;
        Ruangan* asal = ruangPemilik(b->getId());
        if (asal == tujuan) return false;
        if (asal) asal->lepasBeban(b->getId());
        if (tujuan) tujuan->tambahBeban(b);
        return true;
    }
    // ---- perhitungan polimorfik seluruh rumah ----
    double hitungBebanTotal() const {                     // netto (konsumsi - surya)
        double t = 0;
        for (auto* r : daftarRuangan) t += r->hitungBebanRuang();
        return t;
    }
    double hitungKonsumsi() const {
        double t = 0;
        for (auto* r : daftarRuangan) for (auto* b : r->getDaftar()) { double d = b->hitungDaya(); if (d > 0) t += d; }
        return t;
    }
    double hitungProduksi() const {
        double t = 0;
        for (auto* r : daftarRuangan) for (auto* b : r->getDaftar()) { double d = b->hitungDaya(); if (d < 0) t -= d; }
        return t;
    }
    // ---- load shedding ----
    std::vector<std::string> loadShedding() {
        std::vector<std::string> log;
        // Tahap 1: overload per panel ruangan
        for (auto* r : daftarRuangan) {
            while (r->getPanel().cekOverload(r->hitungBebanRuang())) {
                BebanListrik* t = r->cariPrioritasTerendahMenyala();
                if (!t) break;
                t->matikan();
                log.push_back("Panel " + r->getNama() + " overload -> " + t->getNama() +
                              " (prioritas " + std::to_string(t->getPrioritas()) + ") dimatikan");
            }
        }
        // Tahap 2: overload MCB utama rumah
        while (hitungBebanTotal() > batasRumah) {
            BebanListrik* t = nullptr; Ruangan* rt = nullptr;
            for (auto* r : daftarRuangan) {
                BebanListrik* c = r->cariPrioritasTerendahMenyala();
                if (!c) continue;
                if (!t || c->getPrioritas() > t->getPrioritas() ||
                    (c->getPrioritas() == t->getPrioritas() && c->hitungDaya() > t->hitungDaya()))
                { t = c; rt = r; }
            }
            if (!t) break;
            t->matikan();
            log.push_back("Beban rumah melebihi " + fmt(batasRumah, 0) + " W -> " + t->getNama() +
                          " di " + rt->getNama() + " dimatikan");
        }
        for (auto* r : daftarRuangan) r->getPanel().cekOverload(r->hitungBebanRuang());
        if (log.empty()) log.push_back("Load shedding: beban aman, tidak ada perangkat yang dimatikan");
        return log;
    }
    // ---- asosiasi dengan TarifListrikPLN (dipassing sebagai parameter) ----
    double hitungTagihan(const TarifListrikPLN& tarif, double jamPerHari, int hari, double& kwhOut) const {
        double netKw = std::max(0.0, hitungBebanTotal()) / 1000.0;   // hanya energi dari jaringan PLN
        kwhOut = netKw * jamPerHari * hari;
        return tarif.hitungBiaya(kwhOut);
    }
};

// ============================================================================
// 11. RumahPintarApp : pemilik objek (ownership) + logika API untuk GUI web
// ============================================================================
struct JenisPerangkat {
    int id; std::string nama; std::string kelas; double watt; int prioritas;
};
struct Resp { int status; std::string type; std::string body; };

class RumahPintarApp {
    SmartHomeManager                          manager;
    TarifListrikPLN                           tarif;
    std::vector<std::unique_ptr<Ruangan>>     milikRuangan;     // pemilik ruangan
    std::vector<std::unique_ptr<BebanListrik>> milikPerangkat;  // pemilik perangkat
    std::vector<JenisPerangkat>               katalog;
    std::deque<std::string>                   logs;
    int  nextId   = 1;
    int  logSeq   = 0;
    bool autoShed = false;

    // ---------- util ----------
    void addLog(const std::string& s) {
        char b[16]; std::time_t t = std::time(nullptr);
        std::strftime(b, sizeof b, "%H:%M:%S", std::localtime(&t));
        logs.push_front(std::string(b) + "  " + s);
        if (logs.size() > 60) logs.pop_back();
        ++logSeq;
    }
    BebanListrik* cariPerangkat(int id) const {
        for (auto& p : milikPerangkat) if (p->getId() == id) return p.get();
        return nullptr;
    }
    const JenisPerangkat* cariJenis(int id) const {
        for (auto& j : katalog) if (j.id == id) return &j;
        return nullptr;
    }
    std::unique_ptr<BebanListrik> buatPerangkat(const JenisPerangkat& j, int id, const std::string& nama) {
        if (j.kelas == "lampu")       return std::unique_ptr<BebanListrik>(new LampuCerdas(id, nama, j.watt, j.prioritas));
        if (j.kelas == "ac")          return std::unique_ptr<BebanListrik>(new AirConditioner(id, nama, j.watt, j.prioritas));
        if (j.kelas == "waterheater") return std::unique_ptr<BebanListrik>(new WaterHeater(id, nama, j.watt, j.prioritas));
        if (j.kelas == "inverter")    return std::unique_ptr<BebanListrik>(new InverterSurya(id, nama, j.watt, j.prioritas));
        return std::unique_ptr<BebanListrik>(new PerangkatUmum(id, nama, j.watt, j.prioritas, j.nama, j.kelas == "sumber"));
    }
    static bool kelasValid(const std::string& k) {
        return k == "lampu" || k == "ac" || k == "waterheater" || k == "inverter" || k == "umum" || k == "sumber";
    }
    Ruangan* tambahRuanganBaru(const std::string& nama, double batas) {
        milikRuangan.emplace_back(new Ruangan(nextId++, nama, batas));
        manager.tambahRuangan(milikRuangan.back().get());
        return milikRuangan.back().get();
    }
    BebanListrik* tambahPerangkatBaru(const JenisPerangkat& j, Ruangan* r, std::string nama, bool nyala) {
        if (nama.empty()) {
            int n = 1;
            for (auto& p : milikPerangkat) if (p->getNama().compare(0, j.nama.size(), j.nama) == 0) ++n;
            nama = j.nama + " " + std::to_string(n);
        }
        milikPerangkat.push_back(buatPerangkat(j, nextId++, nama));
        BebanListrik* b = milikPerangkat.back().get();
        if (nyala) b->nyalakan();
        if (r) r->tambahBeban(b);
        return b;
    }
    int tambahJenis(const std::string& nama, const std::string& kelas, double watt, int prio) {
        katalog.push_back({nextId++, nama, kelas, watt, prio});
        return katalog.back().id;
    }

    // ---------- param ----------
    typedef std::map<std::string, std::string> Params;
    static std::string getS(const Params& p, const char* k) {
        auto it = p.find(k); return it == p.end() ? "" : trim(it->second);
    }
    static bool getD(const Params& p, const char* k, double& out) {
        auto it = p.find(k);
        if (it == p.end() || trim(it->second).empty()) return false;
        char* end = nullptr; double v = std::strtod(it->second.c_str(), &end);
        if (*end != '\0' || !std::isfinite(v)) return false;
        out = v; return true;
    }
    static double need(const Params& p, const char* k, const char* pesan) {
        double v; if (!getD(p, k, v)) throw std::runtime_error(pesan); return v;
    }

    // ---------- JSON ----------
    std::string devJson(BebanListrik* b) const {
        std::ostringstream o;
        o << "{\"id\":" << b->getId() << ",\"nama\":" << q(b->getNama())
          << ",\"tipe\":" << q(b->tipe()) << ",\"label\":" << q(b->labelJenis())
          << ",\"watt\":" << fmt(b->getDayaNominal(), 0) << ",\"daya\":" << fmt(bulat(b->hitungDaya()))
          << ",\"prioritas\":" << b->getPrioritas() << ",\"menyala\":" << (b->isMenyala() ? "true" : "false")
          << ",\"sumber\":" << (b->adalahSumber() ? "true" : "false") << b->detailJson() << "}";
        return o.str();
    }
public:
    RumahPintarApp() : manager("Rumah Gadang Keluarga", 2200), tarif("R-1 / 1.300 VA", 1444.70) {
        int jLampu = tambahJenis("Lampu Cerdas", "lampu", 12, 2);
        int jAC    = tambahJenis("Air Conditioner", "ac", 900, 3);
        int jWH    = tambahJenis("Pemanas Air", "waterheater", 1200, 4);
        int jInv   = tambahJenis("Inverter Surya", "inverter", 1000, 1);
        int jRice  = tambahJenis("Rice Cooker", "umum", 400, 3);
        int jKulkas= tambahJenis("Kulkas", "umum", 150, 1);
        Ruangan* tengah = tambahRuanganBaru("Ruang Tengah", 1500);
        Ruangan* anjuang= tambahRuanganBaru("Anjuang (Kamar Tidur)", 1300);
        Ruangan* dapua  = tambahRuanganBaru("Dapua (Dapur)", 1800);
        tambahPerangkatBaru(*cariJenis(jLampu), tengah, "Lampu Gantung", true);
        tambahPerangkatBaru(*cariJenis(jAC),    tengah, "AC Ruang Tengah", true);
        tambahPerangkatBaru(*cariJenis(jInv),   tengah, "Panel Surya Atap", true);
        tambahPerangkatBaru(*cariJenis(jLampu), anjuang, "Lampu Tidur", true);
        tambahPerangkatBaru(*cariJenis(jAC),    anjuang, "AC Anjuang", true);
        tambahPerangkatBaru(*cariJenis(jWH),    dapua, "Pemanas Air Dapua", true);
        tambahPerangkatBaru(*cariJenis(jKulkas),dapua, "Kulkas Dua Pintu", true);
        tambahPerangkatBaru(*cariJenis(jRice),  dapua, "Rice Cooker", false);
        addLog("Salamaik datang! Data contoh dimuat. Coba jalankan Load Shedding.");
    }
    ~RumahPintarApp() {}

    std::string stateJson() {
        std::ostringstream o;
        double kons = manager.hitungKonsumsi(), prod = manager.hitungProduksi(), net = manager.hitungBebanTotal();
        o << "{\"rumah\":{\"nama\":" << q(manager.getNamaRumah()) << ",\"batas\":" << fmt(manager.getBatasRumah(), 0) << "}"
          << ",\"ringkasan\":{\"konsumsi\":" << fmt(bulat(kons)) << ",\"produksi\":" << fmt(bulat(prod))
          << ",\"netto\":" << fmt(bulat(net)) << ",\"overload\":" << (net > manager.getBatasRumah() ? "true" : "false") << "}"
          << ",\"tarif\":{\"golongan\":" << q(tarif.getGolongan()) << ",\"perKwh\":" << fmt(tarif.getTarif(), 2) << "}"
          << ",\"auto\":" << (autoShed ? "true" : "false") << ",\"ruangan\":[";
        bool f = true;
        for (auto* r : manager.getRuangan()) {
            double beban = r->hitungBebanRuang();
            r->getPanel().cekOverload(beban);
            if (!f) { o << ","; } f = false;
            o << "{\"id\":" << r->getId() << ",\"nama\":" << q(r->getNama())
              << ",\"batas\":" << fmt(r->getPanel().getBatas(), 0) << ",\"beban\":" << fmt(bulat(beban))
              << ",\"trip\":" << (r->getPanel().isTrip() ? "true" : "false") << ",\"perangkat\":[";
            bool g = true;
            for (auto* b : r->getDaftar()) { if (!g) { o << ","; } g = false; o << devJson(b); }
            o << "]}";
        }
        o << "],\"gudang\":[";
        f = true;
        for (auto& p : milikPerangkat) {
            if (manager.ruangPemilik(p->getId())) continue;
            if (!f) { o << ","; } f = false; o << devJson(p.get());
        }
        o << "],\"katalog\":[";
        f = true;
        for (auto& j : katalog) {
            if (!f) { o << ","; } f = false;
            o << "{\"id\":" << j.id << ",\"nama\":" << q(j.nama) << ",\"kelas\":" << q(j.kelas)
              << ",\"watt\":" << fmt(j.watt, 0) << ",\"prioritas\":" << j.prioritas << "}";
        }
        o << "],\"log\":[";
        f = true;
        for (auto& l : logs) { if (!f) { o << ","; } f = false; o << q(l); }
        o << "]}";
        return o.str();
    }
    Resp ok(const std::string& msg, const std::string& extra = "") {
        return {200, "application/json; charset=utf-8",
                "{\"ok\":true,\"msg\":" + q(msg) + extra + ",\"state\":" + stateJson() + "}"};
    }
    Resp gagal(int status, const std::string& msg) {
        return {status, "application/json; charset=utf-8", "{\"ok\":false,\"error\":" + q(msg) + "}"};
    }

    Resp handle(const std::string& method, const std::string& path, const Params& p) {
        try {
            if (method == "GET" && path == "/api/state") return ok("");
            if (method != "POST") return gagal(404, "Endpoint tidak ditemukan");
            std::string msg; std::string extra;

            if (path == "/api/rumah/nama") {
                if (!manager.setNamaRumah(getS(p, "nama"))) throw std::runtime_error("Nama rumah tidak boleh kosong (maks. 60 karakter)");
                msg = "Nama rumah diganti menjadi \"" + manager.getNamaRumah() + "\"";
            } else if (path == "/api/rumah/batas") {
                if (!manager.setBatasRumah(need(p, "batas", "Batas daya harus berupa angka"))) throw std::runtime_error("Batas daya rumah harus 300 - 50000 W");
                msg = "Batas MCB rumah diatur " + fmt(manager.getBatasRumah(), 0) + " W";
            } else if (path == "/api/ruangan/tambah") {
                std::string nama = getS(p, "nama"); double batas = 1500; getD(p, "batas", batas);
                if (nama.empty()) throw std::runtime_error("Nama ruangan tidak boleh kosong");
                if (batas < 100 || batas > 20000) throw std::runtime_error("Batas panel harus 100 - 20000 W");
                tambahRuanganBaru(nama.substr(0, 40), batas);
                msg = "Ruangan \"" + nama + "\" ditambahkan";
            } else if (path == "/api/ruangan/ubah") {
                Ruangan* r = manager.cariRuangan((int)need(p, "id", "ID ruangan tidak valid"));
                if (!r) throw std::runtime_error("Ruangan tidak ditemukan");
                if (!getS(p, "nama").empty()) r->setNama(getS(p, "nama"));
                double b; if (getD(p, "batas", b) && !r->getPanel().setBatas(b)) throw std::runtime_error("Batas panel harus 100 - 20000 W");
                msg = "Ruangan \"" + r->getNama() + "\" diperbarui";
            } else if (path == "/api/ruangan/hapus") {
                Ruangan* r = manager.lepasRuangan((int)need(p, "id", "ID ruangan tidak valid"));
                if (!r) throw std::runtime_error("Ruangan tidak ditemukan");
                std::string nama = r->getNama(); size_t n = r->getDaftar().size();
                for (auto it = milikRuangan.begin(); it != milikRuangan.end(); ++it)
                    if (it->get() == r) { milikRuangan.erase(it); break; }   // panel ikut musnah (komposisi)
                msg = "Ruangan \"" + nama + "\" dihapus; " + std::to_string(n) + " perangkat dipindah ke gudang (agregasi)";
            } else if (path == "/api/jenis/tambah") {
                std::string nama = getS(p, "nama"), kelas = getS(p, "kelas");
                double watt = need(p, "watt", "Daya (watt) harus berupa angka"), prio = 3; getD(p, "prioritas", prio);
                if (nama.empty()) throw std::runtime_error("Nama jenis perangkat tidak boleh kosong");
                if (!kelasValid(kelas)) throw std::runtime_error("Kelas dasar tidak valid");
                if (watt <= 0 || watt > 20000) throw std::runtime_error("Daya harus 1 - 20000 W");
                if (prio < 1 || prio > 5) throw std::runtime_error("Prioritas harus 1 - 5");
                for (auto& j : katalog) if (j.nama == nama) throw std::runtime_error("Jenis dengan nama itu sudah ada");
                tambahJenis(nama.substr(0, 40), kelas, watt, (int)prio);
                msg = "Jenis perangkat \"" + nama + "\" ditambahkan ke katalog";
            } else if (path == "/api/jenis/hapus") {
                int id = (int)need(p, "id", "ID jenis tidak valid"); bool found = false; std::string nama;
                for (auto it = katalog.begin(); it != katalog.end(); ++it)
                    if (it->id == id) { nama = it->nama; katalog.erase(it); found = true; break; }
                if (!found) throw std::runtime_error("Jenis perangkat tidak ditemukan");
                msg = "Jenis \"" + nama + "\" dihapus dari katalog (perangkat yang sudah terpasang tetap ada)";
            } else if (path == "/api/perangkat/pasang") {
                const JenisPerangkat* j = cariJenis((int)need(p, "jenisId", "Pilih jenis perangkat"));
                if (!j) throw std::runtime_error("Jenis perangkat tidak ditemukan");
                int rid = 0; double d; if (getD(p, "ruanganId", d)) rid = (int)d;
                Ruangan* r = rid ? manager.cariRuangan(rid) : nullptr;
                if (rid && !r) throw std::runtime_error("Ruangan tidak ditemukan");
                BebanListrik* b = tambahPerangkatBaru(*j, r, getS(p, "nama").substr(0, 40), true);
                msg = "\"" + b->getNama() + "\" dipasang " + (r ? "di " + r->getNama() : std::string("ke gudang"));
            } else if (path == "/api/perangkat/hapus") {
                int id = (int)need(p, "id", "ID perangkat tidak valid"); BebanListrik* b = cariPerangkat(id);
                if (!b) throw std::runtime_error("Perangkat tidak ditemukan");
                std::string nama = b->getNama();
                manager.pindahkanPerangkat(b, nullptr);
                for (auto it = milikPerangkat.begin(); it != milikPerangkat.end(); ++it)
                    if (it->get() == b) { milikPerangkat.erase(it); break; }
                msg = "Perangkat \"" + nama + "\" dihapus";
            } else if (path == "/api/perangkat/pindah") {
                BebanListrik* b = cariPerangkat((int)need(p, "id", "ID perangkat tidak valid"));
                if (!b) throw std::runtime_error("Perangkat tidak ditemukan");
                int rid = 0; double d; if (getD(p, "ruanganId", d)) rid = (int)d;
                Ruangan* tujuan = rid ? manager.cariRuangan(rid) : nullptr;
                if (rid && !tujuan) throw std::runtime_error("Ruangan tujuan tidak ditemukan");
                if (!manager.pindahkanPerangkat(b, tujuan)) throw std::runtime_error("Perangkat sudah berada di sana");
                msg = "\"" + b->getNama() + "\" dipindah ke " + (tujuan ? tujuan->getNama() : std::string("gudang"));
            } else if (path == "/api/perangkat/toggle") {
                BebanListrik* b = cariPerangkat((int)need(p, "id", "ID perangkat tidak valid"));
                if (!b) throw std::runtime_error("Perangkat tidak ditemukan");
                if (b->isMenyala()) b->matikan(); else b->nyalakan();
                msg = "\"" + b->getNama() + "\" " + (b->isMenyala() ? "dinyalakan" : "dimatikan");
            } else if (path == "/api/perangkat/atur") {
                BebanListrik* b = cariPerangkat((int)need(p, "id", "ID perangkat tidak valid"));
                if (!b) throw std::runtime_error("Perangkat tidak ditemukan");
                double v;
                if (getD(p, "suhu", v)) { if (!b->setParameter("suhu", v)) throw std::runtime_error("Suhu AC harus antara 16 - 30 C"); msg = b->getNama() + ": suhu " + fmt(v, 0) + " C"; }
                else if (getD(p, "kecerahan", v)) { if (!b->setParameter("kecerahan", v)) throw std::runtime_error("Kecerahan harus 0 - 100 %"); msg = b->getNama() + ": kecerahan " + fmt(v, 0) + " %"; }
                else if (getD(p, "intensitas", v)) { if (!b->setParameter("intensitas", v)) throw std::runtime_error("Intensitas harus 0 - 100 %"); msg = b->getNama() + ": intensitas matahari " + fmt(v, 0) + " %"; }
                else if (getD(p, "watt", v)) { if (!b->setDayaNominal(v)) throw std::runtime_error("Daya nominal harus 1 - 20000 W"); msg = b->getNama() + ": daya nominal " + fmt(v, 0) + " W"; }
                else if (getD(p, "prioritas", v)) { if (!b->setPrioritas((int)v)) throw std::runtime_error("Prioritas harus 1 - 5"); msg = b->getNama() + ": prioritas " + fmt(v, 0); }
                else throw std::runtime_error("Parameter tidak dikenali");
            } else if (path == "/api/tarif") {
                if (!tarif.setTarif(need(p, "perKwh", "Tarif harus berupa angka"))) throw std::runtime_error("Tarif harus 1 - 100000 Rp/kWh");
                msg = "Tarif diatur Rp " + fmt(tarif.getTarif(), 2) + " / kWh";
            } else if (path == "/api/auto") {
                autoShed = need(p, "nilai", "Nilai tidak valid") != 0;
                msg = std::string("Load shedding otomatis ") + (autoShed ? "AKTIF" : "nonaktif");
            } else if (path == "/api/shedding") {
                std::vector<std::string> l = manager.loadShedding();
                for (auto it = l.rbegin(); it != l.rend(); ++it) addLog(*it);
                return ok("Load shedding selesai");
            } else if (path == "/api/tagihan") {
                double jam = need(p, "jam", "Jam per hari harus berupa angka"), hari = 30; getD(p, "hari", hari);
                if (jam <= 0 || jam > 24) throw std::runtime_error("Jam per hari harus 0 - 24");
                if (hari < 1 || hari > 31) throw std::runtime_error("Jumlah hari harus 1 - 31");
                double kwh = 0; double biaya = manager.hitungTagihan(tarif, jam, (int)hari, kwh);
                extra = ",\"tagihan\":{\"kwh\":" + fmt(kwh, 2) + ",\"biaya\":" + fmt(biaya, 0) + ",\"jam\":" + fmt(jam, 1) + ",\"hari\":" + fmt(hari, 0) + "}";
                addLog("Estimasi tagihan: " + fmt(kwh, 2) + " kWh = Rp " + fmt(biaya, 0));
                return ok("Tagihan dihitung", extra);
            } else {
                return gagal(404, "Endpoint tidak ditemukan");
            }
            addLog(msg);
            if (autoShed && path != "/api/auto") {
                std::vector<std::string> l = manager.loadShedding();
                bool aman = l.size() == 1 && l[0].compare(0, 13, "Load shedding") == 0;
                if (!aman) for (auto it = l.rbegin(); it != l.rend(); ++it) addLog("[otomatis] " + *it);
            }
            return ok(msg, extra);
        } catch (const std::exception& e) {
            return gagal(400, e.what());
        }
    }
};

// ============================================================================
//  Web server mini (HTTP/1.1, satu thread, hanya localhost)
// ============================================================================
static std::string urlDecode(const std::string& s) {
    std::string o;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '+') o += ' ';
        else if (s[i] == '%' && i + 2 < s.size() + 0 && std::isxdigit((unsigned char)s[i + 1]) && std::isxdigit((unsigned char)s[i + 2])) {
            o += static_cast<char>(std::strtol(s.substr(i + 1, 2).c_str(), nullptr, 16)); i += 2;
        } else o += s[i];
    }
    return o;
}
static void parseParams(const std::string& s, std::map<std::string, std::string>& out) {
    size_t i = 0;
    while (i < s.size()) {
        size_t amp = s.find('&', i); if (amp == std::string::npos) amp = s.size();
        std::string kv = s.substr(i, amp - i); size_t eq = kv.find('=');
        if (eq != std::string::npos) out[urlDecode(kv.substr(0, eq))] = urlDecode(kv.substr(eq + 1));
        else if (!kv.empty()) out[urlDecode(kv)] = "";
        i = amp + 1;
    }
}
// ---------- debugging: 1 = sukses, 0 = gagal ----------
static void debug(bool sukses, const std::string& pesan) {
    std::cout << (sukses ? "[SUKSES] 1  " : "[GAGAL]  0  ") << pesan << std::endl;
}
// batas tunggu 1 detik, supaya koneksi kosong dari browser tidak membuat server macet
static void setTimeout(sock_t c) {
#ifdef _WIN32
    DWORD ms = 1000;
    setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&ms), sizeof ms);
#else
    timeval tv; tv.tv_sec = 1; tv.tv_usec = 0;
    setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
#endif
}
static bool bacaRequest(sock_t c, std::string& method, std::string& path, std::string& query, std::string& body) {
    setTimeout(c);
    std::string data; char buf[4096];
    size_t headerEnd = std::string::npos, contentLen = 0;
    while (true) {
        int n = recv(c, buf, sizeof buf, 0);
        if (n <= 0) break;
        data.append(buf, static_cast<size_t>(n));
        if (data.size() > (1u << 20)) return false;
        if (headerEnd == std::string::npos) {
            headerEnd = data.find("\r\n\r\n");
            if (headerEnd != std::string::npos) {
                std::string h = data.substr(0, headerEnd);
                std::transform(h.begin(), h.end(), h.begin(), [](unsigned char ch) { return (char)std::tolower(ch); });
                size_t p = h.find("content-length:");
                if (p != std::string::npos) contentLen = static_cast<size_t>(std::strtoul(h.c_str() + p + 15, nullptr, 10));
            }
        }
        if (headerEnd != std::string::npos && data.size() >= headerEnd + 4 + contentLen) break;
    }
    if (headerEnd == std::string::npos) return false;
    size_t eol = data.find("\r\n");
    std::istringstream rl(data.substr(0, eol));
    std::string target, ver; rl >> method >> target >> ver;
    size_t qm = target.find('?');
    path = target.substr(0, qm);
    query = qm == std::string::npos ? "" : target.substr(qm + 1);
    body = data.substr(headerEnd + 4, contentLen);
    return !method.empty() && !path.empty();
}
static void kirim(sock_t c, int status, const std::string& type, const std::string& body) {
    const char* st = status == 200 ? "OK" : status == 400 ? "Bad Request" : "Not Found";
    std::ostringstream h;
    h << "HTTP/1.1 " << status << " " << st << "\r\nContent-Type: " << type
      << "\r\nContent-Length: " << body.size() << "\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n";
    std::string out = h.str() + body;
    size_t sent = 0;
    while (sent < out.size()) {
        int n = send(c, out.data() + sent, static_cast<int>(out.size() - sent), SEND_FLAGS);
        if (n <= 0) break;
        sent += static_cast<size_t>(n);
    }
}
static bool bacaFile(const std::string& path, std::string& isi) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    std::ostringstream ss; ss << f.rdbuf(); isi = ss.str(); return true;
}

int main(int argc, char** argv) {
    const char* envPort = std::getenv("PORT");     // diisi oleh layanan hosting (Render)
    int port = argc > 1 ? std::atoi(argv[1]) : (envPort ? std::atoi(envPort) : 8080);
    if (port <= 0 || port > 65535) port = 8080;
#ifdef _WIN32
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) { std::cerr << "WSAStartup gagal\n"; return 1; }
#endif
    sock_t srv = socket(AF_INET, SOCK_STREAM, 0);
    if (srv == INVALID_SOCKET) { debug(false, "Membuat socket"); return 1; }
    debug(true, "Membuat socket");
    int yes = 1;
    setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&yes), sizeof yes);
    sockaddr_in addr; std::memset(&addr, 0, sizeof addr);
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<unsigned short>(port));
    // di komputer sendiri: hanya localhost. Di hosting: terima akses dari internet.
    addr.sin_addr.s_addr = htonl(envPort ? INADDR_ANY : INADDR_LOOPBACK);
    if (bind(srv, reinterpret_cast<sockaddr*>(&addr), sizeof addr) != 0 || listen(srv, 16) != 0) {
        debug(false, "Membuka port " + std::to_string(port) + " (sedang dipakai? tutup program lama)");
        return 1;
    }
    debug(true, "Membuka port " + std::to_string(port));
    std::string cekHtml;
    debug(bacaFile("web/index.html", cekHtml) || bacaFile("index.html", cekHtml) || bacaFile("../web/index.html", cekHtml),
          "Membaca file index.html");
    RumahPintarApp app;
    debug(true, "Memuat data rumah");
    std::cout << "==============================================\n"
              << "  RUMAH GADANG PINTAR sedang berjalan\n"
              << "  Buka di browser: http://127.0.0.1:" << port << "\n"
              << "  Tekan Ctrl+C untuk berhenti\n"
              << "==============================================" << std::endl;
#ifdef _WIN32
    std::system(("start http://127.0.0.1:" + std::to_string(port)).c_str());   // buka browser otomatis
#endif
    while (true) {
        sock_t c = accept(srv, nullptr, nullptr);
        if (c == INVALID_SOCKET) continue;
        std::string method, path, query, body;
        if (bacaRequest(c, method, path, query, body)) {
            if (method == "GET" && (path == "/" || path == "/index.html")) {
                std::string html;
                bool ada = bacaFile("web/index.html", html) || bacaFile("index.html", html) || bacaFile("../web/index.html", html);
                debug(ada, "Membuka halaman web");
                if (ada)
                    kirim(c, 200, "text/html; charset=utf-8", html);
                else
                    kirim(c, 404, "text/plain; charset=utf-8", "File web/index.html tidak ditemukan. Jalankan program dari folder proyek.");
            } else if (path.compare(0, 5, "/api/") == 0) {
                std::map<std::string, std::string> params;
                parseParams(query, params); parseParams(body, params);
                Resp r = app.handle(method, path, params);
                debug(r.status == 200, method + " " + path);
                kirim(c, r.status, r.type, r.body);
            } else {
                kirim(c, 404, "text/plain; charset=utf-8", "Tidak ditemukan");
            }
        }
        CLOSESOCK(c);
    }
    return 0;
}
