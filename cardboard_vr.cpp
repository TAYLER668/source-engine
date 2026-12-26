// Cardboard-style VR: side-by-side stereo + gyroscope head tracking
#include "cbase.h"
#include "cardboard_vr.h"
#include "viewrender.h"
#include "ienginevgui.h"
#include "sourcevr/isourcevirtualreality.h"

#ifdef ANDROID
#include <android/sensor.h>
#include <android/looper.h>
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

static ConVar vr_cardboard( "vr_cardboard", "0", FCVAR_ARCHIVE, "Side-by-side VR mode" );
static ConVar vr_cardboard_gyro( "vr_cardboard_gyro", "1", FCVAR_ARCHIVE, "Look around with the gyroscope in VR mode" );
static ConVar vr_cardboard_flip( "vr_cardboard_flip", "0", FCVAR_ARCHIVE, "Set if the phone is rotated the other way (top edge to the right)" );
static ConVar vr_cardboard_sens( "vr_cardboard_sens", "1.0", FCVAR_ARCHIVE, "Head rotation multiplier" );
static ConVar vr_cardboard_ipd( "vr_cardboard_ipd", "2.5", FCVAR_ARCHIVE, "Eye separation in game units" );
static ConVar vr_cardboard_fov( "vr_cardboard_fov", "90", FCVAR_ARCHIVE, "Horizontal FOV per eye", true, 60.0f, true, 120.0f );

bool CardboardVR_IsActive()
{
	return vr_cardboard.GetBool() && !UseVR();
}

// Keeps weapon zoom working: scales tan(fov/2) of the eye by the current zoom factor
static float EyeFOV( float flCurrent, float flNormal )
{
	float flZoom = tan( DEG2RAD( flCurrent ) * 0.5f ) / tan( DEG2RAD( flNormal ) * 0.5f );
	return RAD2DEG( 2.0f * atan( tan( DEG2RAD( vr_cardboard_fov.GetFloat() ) * 0.5f ) * flZoom ) );
}

void CardboardVR_RenderEyes( CViewRender *pViewRender, const CViewSetup &view, int nClearFlags, int whatToDraw )
{
	static ConVarRef default_fov( "default_fov" );

	// "view.fov" was already widened for the full screen, so compare with an equally widened default
	float flRatio = engine->GetScreenAspectRatio() * 0.75f;
	float flNormal = RAD2DEG( 2.0f * atan( tan( DEG2RAD( default_fov.GetFloat() ) * 0.5f ) * flRatio ) );

	Vector vecRight;
	AngleVectors( view.angles, NULL, &vecRight, NULL );

	int nHalf = view.width / 2;

	for ( int i = 0; i < 2; i++ )
	{
		CViewSetup eye = view;

		eye.x = eye.m_nUnscaledX = view.x + i * nHalf;
		eye.width = eye.m_nUnscaledWidth = nHalf;
		eye.m_flAspectRatio = (float)nHalf / (float)view.height;
		eye.fov = EyeFOV( view.fov, flNormal );
		eye.origin = view.origin + vecRight * ( ( i ? 0.5f : -0.5f ) * vr_cardboard_ipd.GetFloat() );

		// Full-screen post effects don't handle a half-screen viewport well
		eye.m_bDoBloomAndToneMapping = false;
		eye.m_bRenderToSubrectOfLargerScreen = true;

		int flags = whatToDraw;
		if ( i )
			flags |= RENDERVIEW_SUPPRESSMONITORRENDERING;

		pViewRender->RenderView( eye, nClearFlags, flags );
	}
}

#ifdef ANDROID

static ASensorEventQueue *s_pQueue = NULL;
static const ASensor *s_pGyro = NULL;
static bool s_bEnabled = false;
static int64_t s_nLastTime = 0;

static bool GyroInit()
{
	static bool s_bTried = false;
	if ( s_bTried )
		return s_pQueue != NULL;
	s_bTried = true;

	ASensorManager *pManager = ASensorManager_getInstance();
	if ( pManager )
		s_pGyro = ASensorManager_getDefaultSensor( pManager, ASENSOR_TYPE_GYROSCOPE );

	if ( !s_pGyro )
	{
		Warning( "VR: this device has no gyroscope\n" );
		return false;
	}

	ALooper *pLooper = ALooper_forThread();
	if ( !pLooper )
		pLooper = ALooper_prepare( ALOOPER_PREPARE_ALLOW_NON_CALLBACKS );

	s_pQueue = ASensorManager_createEventQueue( pManager, pLooper, 1, NULL, NULL );
	return s_pQueue != NULL;
}

void CardboardVR_GyroMove()
{
	bool bWant = CardboardVR_IsActive() && vr_cardboard_gyro.GetBool();

	if ( bWant != s_bEnabled )
	{
		if ( !GyroInit() )
			return;

		if ( bWant )
		{
			ASensorEventQueue_enableSensor( s_pQueue, s_pGyro );
			ASensorEventQueue_setEventRate( s_pQueue, s_pGyro, 5000 ); // microseconds
			s_nLastTime = 0;
		}
		else
		{
			ASensorEventQueue_disableSensor( s_pQueue, s_pGyro );
		}
		s_bEnabled = bWant;
	}

	if ( !s_bEnabled )
		return;

	// Integrate every sample since the last call. Sensor axes are relative to portrait orientation.
	float flYaw = 0.0f, flPitch = 0.0f;
	ASensorEvent event;
	while ( ASensorEventQueue_getEvents( s_pQueue, &event, 1 ) > 0 )
	{
		float dt = s_nLastTime ? ( event.timestamp - s_nLastTime ) * 1e-9f : 0.0f;
		s_nLastTime = event.timestamp;

		if ( dt <= 0.0f || dt > 0.1f )
			continue;

		flYaw += event.vector.x * dt;
		flPitch += event.vector.y * dt;
	}

	// The queue is still drained while the menu is open, so the view doesn't jump afterwards
	if ( enginevgui->IsGameUIVisible() || engine->IsPaused() )
		return;

	float flScale = RAD2DEG( 1.0f ) * vr_cardboard_sens.GetFloat() * ( vr_cardboard_flip.GetBool() ? -1.0f : 1.0f );

	QAngle angles;
	engine->GetViewAngles( angles );
	angles[YAW] = AngleNormalize( angles[YAW] + flYaw * flScale );
	angles[PITCH] = clamp( angles[PITCH] + flPitch * flScale, -89.0f, 89.0f );
	engine->SetViewAngles( angles );
}

#else

void CardboardVR_GyroMove()
{
}

#endif // ANDROID
