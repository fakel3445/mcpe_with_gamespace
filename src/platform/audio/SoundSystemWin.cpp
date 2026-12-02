#include "SoundSystemWin.h"

#ifdef WIN32

#include "../../client/sound/Sound.h"
#include <windows.h>
#include <mmsystem.h>
#include <cmath>
#include <string.h>
#pragma comment(lib, "winmm.lib")

namespace {

const int OUT_RATE   = 44100;
const int NUM_BUFS   = 4;
const int BUF_FRAMES = 1024;   // ~23 ms each, ~93 ms in total
const int MAX_VOICES = 32;

struct Voice {
	bool active;
	const char* data;      // PCM of the sound (stays valid: it is compiled into the exe)
	int numFrames, channels, byteWidth;
	double pos, step;      // position in source frames, source frames per output frame
	float gl, gr;          // left / right gain
};

} // namespace

struct SoundSystemWin::Impl {
	HWAVEOUT hwo;
	HANDLE event, thread;
	CRITICAL_SECTION cs;
	volatile bool quit, ok;
	WAVEHDR hdr[NUM_BUFS];
	short* bufs[NUM_BUFS];
	Voice voices[MAX_VOICES];

	Impl() : hwo(NULL), event(NULL), thread(NULL), quit(false), ok(false) {
		InitializeCriticalSection(&cs);
		memset(hdr, 0, sizeof(hdr));
		memset(voices, 0, sizeof(voices));
		for (int i = 0; i < NUM_BUFS; ++i) bufs[i] = NULL;
	}

	// fills one buffer with the mix of all active voices
	void mix(short* out) {
		int acc[BUF_FRAMES * 2];
		memset(acc, 0, sizeof(acc));
		EnterCriticalSection(&cs);
		for (int v = 0; v < MAX_VOICES; ++v) {
			Voice& s = voices[v];
			if (!s.active) continue;
			const int ch = s.channels, bw = s.byteWidth;
			for (int i = 0; i < BUF_FRAMES; ++i) {
				int p = (int)s.pos;
				if (p >= s.numFrames - 1) { s.active = false; break; }
				float f = (float)(s.pos - p);
				float l, r;
				const char* a = s.data + (size_t)p * ch * bw;
				const char* b = a + ch * bw;
				if (bw == 2) {
					const short* sa = (const short*)a; const short* sb = (const short*)b;
					l = sa[0] + (sb[0] - sa[0]) * f;
					r = ch > 1 ? sa[1] + (sb[1] - sa[1]) * f : l;
				} else { // 8 bit unsigned
					const unsigned char* ua = (const unsigned char*)a; const unsigned char* ub = (const unsigned char*)b;
					l = ((ua[0] - 128) + ((int)ub[0] - (int)ua[0]) * f) * 256.0f;
					r = ch > 1 ? ((ua[1] - 128) + ((int)ub[1] - (int)ua[1]) * f) * 256.0f : l;
				}
				acc[i * 2]     += (int)(l * s.gl);
				acc[i * 2 + 1] += (int)(r * s.gr);
				s.pos += s.step;
			}
		}
		LeaveCriticalSection(&cs);
		for (int i = 0; i < BUF_FRAMES * 2; ++i) {
			int x = acc[i];
			out[i] = (short)(x > 32767 ? 32767 : (x < -32768 ? -32768 : x));
		}
	}

	void run() {
		for (int i = 0; i < NUM_BUFS; ++i) { mix(bufs[i]); waveOutWrite(hwo, &hdr[i], sizeof(WAVEHDR)); }
		while (!quit) {
			WaitForSingleObject(event, 40);
			for (int i = 0; i < NUM_BUFS && !quit; ++i) {
				if (hdr[i].dwFlags & WHDR_DONE) {
					mix(bufs[i]);
					waveOutWrite(hwo, &hdr[i], sizeof(WAVEHDR));
				}
			}
		}
	}

	static DWORD WINAPI threadProc(LPVOID p) { ((Impl*)p)->run(); return 0; }
};

SoundSystemWin::SoundSystemWin() : impl(NULL), yaw(0) {}

SoundSystemWin::~SoundSystemWin()
{
	if (!impl) return;
	impl->quit = true;
	if (impl->event) SetEvent(impl->event);
	if (impl->thread) { WaitForSingleObject(impl->thread, 1000); CloseHandle(impl->thread); }
	if (impl->hwo) {
		waveOutReset(impl->hwo);
		for (int i = 0; i < NUM_BUFS; ++i) if (impl->hdr[i].dwFlags & WHDR_PREPARED) waveOutUnprepareHeader(impl->hwo, &impl->hdr[i], sizeof(WAVEHDR));
		waveOutClose(impl->hwo);
	}
	for (int i = 0; i < NUM_BUFS; ++i) delete[] impl->bufs[i];
	if (impl->event) CloseHandle(impl->event);
	DeleteCriticalSection(&impl->cs);
	delete impl;
}

// opens the device on first use (the game may start without any sound being played)
void SoundSystemWin::start()
{
	if (impl) return;
	impl = new Impl();
	WAVEFORMATEX fmt;
	memset(&fmt, 0, sizeof(fmt));
	fmt.wFormatTag = WAVE_FORMAT_PCM;
	fmt.nChannels = 2;
	fmt.nSamplesPerSec = OUT_RATE;
	fmt.wBitsPerSample = 16;
	fmt.nBlockAlign = fmt.nChannels * fmt.wBitsPerSample / 8;
	fmt.nAvgBytesPerSec = fmt.nSamplesPerSec * fmt.nBlockAlign;
	impl->event = CreateEvent(NULL, FALSE, FALSE, NULL);
	if (waveOutOpen(&impl->hwo, WAVE_MAPPER, &fmt, (DWORD_PTR)impl->event, 0, CALLBACK_EVENT) != MMSYSERR_NOERROR) { impl->hwo = NULL; return; }
	for (int i = 0; i < NUM_BUFS; ++i) {
		impl->bufs[i] = new short[BUF_FRAMES * 2];
		memset(impl->bufs[i], 0, BUF_FRAMES * 2 * sizeof(short));
		impl->hdr[i].lpData = (LPSTR)impl->bufs[i];
		impl->hdr[i].dwBufferLength = BUF_FRAMES * 2 * sizeof(short);
		if (waveOutPrepareHeader(impl->hwo, &impl->hdr[i], sizeof(WAVEHDR)) != MMSYSERR_NOERROR) return;
	}
	impl->ok = true;
	impl->thread = CreateThread(NULL, 0, Impl::threadProc, impl, 0, NULL);
	if (impl->thread) SetThreadPriority(impl->thread, THREAD_PRIORITY_ABOVE_NORMAL);
	else impl->ok = false;
}

bool SoundSystemWin::isAvailable() { start(); return impl && impl->ok; }

void SoundSystemWin::setListenerAngle(float deg) { yaw = deg; }

void SoundSystemWin::playAt(const SoundDesc& d, float x, float y, float z, float volume, float pitch)
{
	if (!d.isValid() || d.numFrames < 2 || volume <= 0) return;
	if (d.byteWidth != 2 && d.byteWidth != 1) return;
	if (d.channels < 1 || d.channels > 2) return;
	start();
	if (!impl || !impl->ok) return;
	if (pitch < 0.25f) pitch = 0.25f; else if (pitch > 4.0f) pitch = 4.0f;

	// stereo position from the direction of the sound relative to where the player looks
	float pan = 0;
	const float dist = std::sqrt(x * x + z * z);
	if (dist > 0.01f) {
		const float a = yaw * 3.14159265f / 180.0f;
		pan = (x * -std::cos(a) + z * -std::sin(a)) / dist;   // +1 = right
		pan *= 0.7f;
	}
	const float ang = (pan + 1.0f) * 0.78539816f;             // 0..pi/2
	const float gl = volume * std::cos(ang) * 1.4142f, gr = volume * std::sin(ang) * 1.4142f;

	EnterCriticalSection(&impl->cs);
	int slot = -1; double best = -1;
	for (int i = 0; i < MAX_VOICES; ++i) {
		if (!impl->voices[i].active) { slot = i; break; }
		double done = impl->voices[i].pos / impl->voices[i].numFrames;   // steal the one that is closest to its end
		if (done > best) { best = done; slot = i; }
	}
	Voice& v = impl->voices[slot];
	v.data = d.frames; v.numFrames = d.numFrames; v.channels = d.channels; v.byteWidth = d.byteWidth;
	v.pos = 0; v.step = (double)d.frameRate * pitch / OUT_RATE;
	v.gl = gl; v.gr = gr;
	v.active = true;
	LeaveCriticalSection(&impl->cs);
}

#else  // not Windows: nothing to compile
#endif
