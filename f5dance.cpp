// F5Dance - plugin AML terpisah: tombol F5 di panel bawaan client SAMP
extern "C" {
    void* dlopen(const char*, int);
    void* dlsym(void*, const char*);
    int __android_log_print(int, const char*, const char*, ...);
    void* fopen(const char*, const char*);
    int fclose(void*);
    unsigned long fwrite(const void*, unsigned long, unsigned long, void*);
    int snprintf(char*, unsigned long, const char*, ...);
    void* calloc(unsigned long, unsigned long);
    int mprotect(void*, unsigned long, int);
    int getpagesize(void);
}
#define EXPORT extern "C" __attribute__((visibility("default")))
static void* logOpen() { return fopen("/storage/emulated/0/Android/data/com.sampmobilerp.game/f5dance_log.txt", "a"); }
#define LOG(...) do { __android_log_print(4, "F5Dance", __VA_ARGS__); \
    char l_[256]; int n_ = snprintf(l_, sizeof(l_) - 1, __VA_ARGS__); if (n_ > 254) n_ = 254; l_[n_++] = '\n'; \
    void* f_ = logOpen(); if (f_) { fwrite(l_, 1, n_, f_); fclose(f_); } } while (0)

struct ModInfo {
    char szGUID[48]; char szName[48]; char szVersion[24]; char szAuthor[48];
    unsigned short major, minor, revision, build;
};
static ModInfo modinfo = { "net.custom.f5dance", "F5Dance", "1.2", "custom", 1, 2, 0, 0 };

// Tombol F5 di panel bawaan client. Tahan = tulis "1" ke f5dance.flag (dibaca Dance.lua)
#define F5_FLAG "/storage/emulated/0/Android/data/com.sampmobilerp.game/f5dance.flag"
typedef void (*CtorFn)(void*);
static CtorFn origPanelCtor;
typedef void (*DrawFn)(void*, void*);
static DrawFn origPanelDraw;
static void (*cbuttonCtor)(void*, const void*, float);
static void (*addChildAt)(void*, int, void*);
static float* uiFontSize;
static unsigned char* f5Button;
static void* panelVtable[13];        // salinan vtable ButtonPanel
static bool f5Held = false;
static unsigned char* panelOpen;

static void writeFlag(bool on) {
    void* f = fopen(F5_FLAG, "w");
    if (f) { fwrite(on ? "1" : "0", 1, 1, f); fclose(f); }
}

// Dipanggil tiap frame selama panel digambar
static void hookPanelDraw(void* panel, void* renderer) {
    // OpenButton: 1 = panel terbuka (>>), 0 = tertutup (<<). CButton::draw ikut flag ini,
    // tapi sentuhannya tidak, jadi tombol tersembunyi harus diabaikan di sini
    bool held = *panelOpen && f5Button[0x3C];       // 0x3C = sedang ditekan
    if (held != f5Held) { f5Held = held; writeFlag(held); }
    origPanelDraw(panel, renderer);
}

static void hookPanelCtor(void* panel) {
    LOG("F5: panel sedang dibuat");
    origPanelCtor(panel);
    f5Button = (unsigned char*)calloc(1, 0xC0);      // ukuran CButton
    if (!f5Button) return;
    unsigned char label[24] = { 4, 'F', '5' };       // std::string pendek libc++
    cbuttonCtor(f5Button, label, *uiFontSize * 0.5f);

    // sisipkan sebelum tombol ">>" (panel+0x88)
    void* toggle = *(void**)((char*)panel + 0x88);
    void** it = *(void***)((char*)panel + 0x50);
    void** end = *(void***)((char*)panel + 0x58);
    int index = 0;
    while (it + index < end && it[index] != toggle) ++index;
    addChildAt(panel, index, f5Button);

    void** vt = *(void***)panel;
    for (int i = 0; i < 13; ++i) panelVtable[i] = vt[i - 2];
    origPanelDraw = (DrawFn)panelVtable[3];          // slot 1 = draw
    panelVtable[3] = (void*)hookPanelDraw;
    *(void***)panel = panelVtable + 2;
    LOG("tombol F5 ditambahkan ke panel");
}

// Tidak pakai inline hook (di v1.1 bikin rekursi). Cukup ganti satu entri GOT:
// alamat yang dipakai client untuk memanggil ButtonPanel::ButtonPanel()
#define OFF_CTOR 0x3682b4      // offset ctor di libMultiSA.so
#define OFF_SLOT 0x44f260      // offset entri GOT-nya
static void setupF5() {
    writeFlag(false);
    void* samp = dlopen("libMultiSA.so", 2);
    if (!samp) { LOG("F5: libMultiSA tidak ketemu"); return; }
    char* ctor = (char*)dlsym(samp, "_ZN11ButtonPanelC1Ev");
    cbuttonCtor = (void (*)(void*, const void*, float))dlsym(samp,
        "_ZN7CButtonC1ERKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEEf");
    addChildAt = (void (*)(void*, int, void*))dlsym(samp, "_ZN6Widget8addChildEiPS_");
    uiFontSize = (float*)dlsym(samp, "_ZN10UISettings10m_fontSizeE");
    panelOpen = (unsigned char*)dlsym(samp, "OpenButton");
    if (!ctor || !cbuttonCtor || !addChildAt || !uiFontSize || !panelOpen) { LOG("F5: simbol tidak ketemu"); return; }
    void** slot = (void**)(ctor - OFF_CTOR + OFF_SLOT);
    // versi client beda = jangan sentuh apa pun
    if (*slot != (void*)ctor) { LOG("F5: versi libMultiSA tidak cocok, tombol tidak dipasang"); return; }
    unsigned long ps = getpagesize();
    void* page = (void*)((unsigned long)slot & ~(ps - 1));
    if (mprotect(page, ps, 3)) { LOG("F5: mprotect gagal"); return; }
    origPanelCtor = (CtorFn)ctor;
    *slot = (void*)hookPanelCtor;
    LOG("F5: terpasang, menunggu panel dibuat");
}

EXPORT ModInfo* __GetModInfo() { return &modinfo; }

EXPORT void OnModLoad() {
    LOG("F5Dance 1.2 OnModLoad");
    setupF5();
}
