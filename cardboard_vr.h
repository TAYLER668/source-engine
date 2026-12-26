// Cardboard-style VR: side-by-side stereo + gyroscope head tracking
#ifndef CARDBOARD_VR_H
#define CARDBOARD_VR_H
#ifdef _WIN32
#pragma once
#endif

class CViewRender;
class CViewSetup;

bool CardboardVR_IsActive();
void CardboardVR_RenderEyes( CViewRender *pViewRender, const CViewSetup &view, int nClearFlags, int whatToDraw );
void CardboardVR_GyroMove();

#endif // CARDBOARD_VR_H
