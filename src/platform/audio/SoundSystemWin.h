#ifndef SoundSystemWin_H__
#define SoundSystemWin_H__

#include "SoundSystem.h"

// Windows sound output: a small software mixer on top of waveOut (winmm).
// Coordinates given to playAt() are relative to the listener (SoundEngine translates them).
class SoundSystemWin : public SoundSystem
{
public:
	SoundSystemWin();
	virtual ~SoundSystemWin();

	virtual bool isAvailable();
	virtual void setListenerAngle(float deg);
	virtual void playAt(const SoundDesc& desc, float x, float y, float z, float volume, float pitch);

private:
	struct Impl;
	Impl* impl;
	float yaw;
	void start();
};

#endif /*SoundSystemWin_H__ */
