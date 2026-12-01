// The game's sound in VR. The game plays through DirectSound (FMOD's DirectSound output), and
// DirectSound silences every buffer that was not created with DSBCAPS_GLOBALFOCUS while the
// window given to SetCooperativeLevel is not the foreground window. In VR that window is rarely
// in front (SteamVR, the headset's streaming app), so the sound stopped once the focus moved,
// right after the SEGA logo. VR modes: every secondary buffer the game creates gets
// DSBCAPS_GLOBALFOCUS, so it keeps playing whatever window is in front.
//
// How: a DirectSound object of our own (each interface the game might use: IDirectSound and
// IDirectSound8) gives the method table dsound.dll shares between all its objects; its
// CreateSoundBuffer slot is patched there, so the game's objects use the hook however it made
// them (an import, or FMOD loading dsound.dll itself). Started on a thread from DllMain (dsound
// can't be loaded under the loader lock); the game creates its sound objects seconds later.
#include "common.h"

#include <mmsystem.h>
#include <dsound.h>

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstring>

namespace hv {

namespace {

using CreateBuffer_t = HRESULT(STDMETHODCALLTYPE*)(IUnknown*, LPCDSBUFFERDESC, LPDIRECTSOUNDBUFFER*, LPUNKNOWN);
constexpr int kCreateSoundBuffer = 3;  // IUnknown's 3 methods, then CreateSoundBuffer

struct Table {
    void** vtbl = nullptr;
    CreateBuffer_t orig = nullptr;
};
Table g_tables[2];
std::atomic<int> g_buffers{0};

HRESULT STDMETHODCALLTYPE hk_create_buffer(IUnknown* self, LPCDSBUFFERDESC desc, LPDIRECTSOUNDBUFFER* out, LPUNKNOWN outer) {
    CreateBuffer_t orig = nullptr;
    void** vtbl = *reinterpret_cast<void***>(self);
    for (const Table& t : g_tables)
        if (t.vtbl == vtbl && t.orig) orig = t.orig;
    if (!orig) orig = g_tables[0].orig;  // cannot happen: only patched tables lead here
    if (!desc || desc->dwSize < offsetof(DSBUFFERDESC, dwFlags) + sizeof(DWORD) || (desc->dwFlags & DSBCAPS_PRIMARYBUFFER) ||
        (desc->dwFlags & DSBCAPS_GLOBALFOCUS))
        return orig(self, desc, out, outer);
    DSBUFFERDESC d{};
    memcpy(&d, desc, (std::min)(size_t(desc->dwSize), sizeof d));
    d.dwFlags |= DSBCAPS_GLOBALFOCUS;
    const HRESULT hr = orig(self, &d, out, outer);
    if (g_buffers++ < 5)
        logf("audio: sound buffer %lu bytes, flags %08lx + global focus -> %08lx", d.dwBufferBytes, desc->dwFlags, static_cast<unsigned long>(hr));
    return hr;
}

void patch_table(int i, IUnknown* obj) {
    void** vtbl = *reinterpret_cast<void***>(obj);
    for (const Table& t : g_tables)
        if (t.vtbl == vtbl) return;  // the same table as the other interface's: patched already
    void* orig = nullptr;
    if (patch_vtbl(obj, kCreateSoundBuffer, reinterpret_cast<void*>(hk_create_buffer), &orig)) {
        g_tables[i].orig = reinterpret_cast<CreateBuffer_t>(orig);
        g_tables[i].vtbl = vtbl;  // last: the hook looks tables up by it
    }
}

DWORD WINAPI focus_thread(void*) {
    HMODULE ds = LoadLibraryW(L"dsound.dll");  // kept loaded: the patched table lives in it
    if (!ds) {
        logf("audio: dsound.dll could not be loaded; the game's sound may stop when its window is not in front");
        return 0;
    }
    using Create8_t = HRESULT(WINAPI*)(LPCGUID, LPDIRECTSOUND8*, LPUNKNOWN);
    using Create_t = HRESULT(WINAPI*)(LPCGUID, LPDIRECTSOUND*, LPUNKNOWN);
    auto create8 = reinterpret_cast<Create8_t>(GetProcAddress(ds, "DirectSoundCreate8"));
    auto create = reinterpret_cast<Create_t>(GetProcAddress(ds, "DirectSoundCreate"));
    int patched = 0;
    LPDIRECTSOUND8 d8 = nullptr;
    if (create8 && SUCCEEDED(create8(nullptr, &d8, nullptr)) && d8) {
        patch_table(0, d8);
        d8->Release();
        ++patched;
    }
    LPDIRECTSOUND d = nullptr;
    if (create && SUCCEEDED(create(nullptr, &d, nullptr)) && d) {
        patch_table(1, d);
        d->Release();
        ++patched;
    }
    if (patched)
        logf("audio: the game's sound keeps playing when its window is not in front (DirectSound global focus, %s)",
             g_tables[0].vtbl && g_tables[1].vtbl ? "two method tables" : "one method table");
    else
        logf("audio: no DirectSound device (no audio output?); global focus not set");
    return 0;
}

}  // namespace

void start_audio_focus() { CloseHandle(CreateThread(nullptr, 0, focus_thread, nullptr, 0, nullptr)); }

}  // namespace hv
