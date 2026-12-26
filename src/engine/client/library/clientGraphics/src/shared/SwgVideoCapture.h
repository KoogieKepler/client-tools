// ======================================================================
//
// SwgVideoCapture.h
// copyright (c) 2009 Sony Online Entertainment
//
// ======================================================================

#ifndef VIDEOCAPTURE_SWGVIDEOCAPTURE_H
#define VIDEOCAPTURE_SWGVIDEOCAPTURE_H

#include "../../../../../../engine/shared/library/sharedFoundation/include/public/sharedFoundation/Production.h"

// Video capture depends on precompiled x86-only libs (VideoCapture, SoeUtil,
// AudioCapture, ...), so it is compiled out on x64. Callers must test
// SWG_VIDEO_CAPTURE_ENABLED rather than PRODUCTION.
#if PRODUCTION == 0 && !defined(_WIN64)
#define SWG_VIDEO_CAPTURE_ENABLED 1
#else
#define SWG_VIDEO_CAPTURE_ENABLED 0
#endif

#if SWG_VIDEO_CAPTURE_ENABLED

namespace AudioCapture
{

class IManager;

} // AudioCapture

namespace VideoCapture
{

void install(); // Installs SoeUtilMemoryAdapter

namespace SingleUse
{

class ICallback
{
public:
	virtual ~ICallback(){}
	virtual void OnStart() = 0;
	virtual void OnStop() = 0;
};

void config(int resolution, int seconds, int quality, const char* filename, AudioCapture::IManager* pAudioCaptureManager);
void start(VideoCapture::SingleUse::ICallback* pVideoCaptureCallback, AudioCapture::IManager* pAudioCaptureManager);
void stop();
void run();

} // SingleUse

} // VideoCapture

#endif // SWG_VIDEO_CAPTURE_ENABLED

#endif // VIDEOCAPTURE_SWGVIDEOCAPTURE_H
