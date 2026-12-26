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
static ModInfo modinfo = { "net.custom.f5dance", "F5Dance", "1.1", "custom", 1, 1, 0, 0 };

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

template <typename H> static void setupF5(H hook, void* aml) {
    writeFlag(false);
    void* samp = dlopen("libMultiSA.so", 2);
    if (!samp) { LOG("F5: libMultiSA tidak ketemu"); return; }
    void* ctor = dlsym(samp, "_ZN11ButtonPanelC1Ev");
    cbuttonCtor = (void (*)(void*, const void*, float))dlsym(samp,
        "_ZN7CButtonC1ERKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEEf");
    addChildAt = (void (*)(void*, int, void*))dlsym(samp, "_ZN6Widget8addChildEiPS_");
    uiFontSize = (float*)dlsym(samp, "_ZN10UISettings10m_fontSizeE");
    panelOpen = (unsigned char*)dlsym(samp, "OpenButton");
    if (!ctor || !cbuttonCtor || !addChildAt || !uiFontSize || !panelOpen) { LOG("F5: simbol tidak ketemu"); return; }
    LOG("F5: hook panel=%d", hook(aml, ctor, (void*)hookPanelCtor, (void**)&origPanelCtor));
}

EXPORT ModInfo* __GetModInfo() { return &modinfo; }

EXPORT void OnModLoad() {
    LOG("F5Dance 1.1 OnModLoad");
    void* loader = dlopen("libAML.so", 2);
    auto getInterface = loader ? (void* (*)(const char*))dlsym(loader, "GetInterface") : nullptr;
    void* aml = getInterface ? getInterface("AMLInterface") : nullptr;
    if (!aml) { LOG("AML tidak ketemu"); return; }
    // IAML vtable index 6 = Hook(addr, pengganti, &asli)
    typedef bool (*HookFn)(void*, void*, void*, void**);
    setupF5((HookFn)(*(void***)aml)[6], aml);
}
