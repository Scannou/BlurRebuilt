// [Blur2PC] Not retail: steering wheels on PC (DirectInput), fed into the Xbox pad device.
//
// Retail Blur PC reads only XInput pads, the keyboard and the mouse. A DirectInput wheel (Thrustmaster T300,
// Moza R9, ...) is read here and merged into C_Pad360 (Pad360.cpp), so every pad binding, menu and option works
// with it: steering on the left stick, gas and brake on the triggers, wheel buttons and the hat on pad buttons.
// A pad can still be used at the same time.
//
// Settings in BlurRebuilt.ini (system/misc/BlurRebuiltSettings.h), all optional:
//   wheel=off                     do not use a wheel
//   wheel_device=T300             part of the wheel's name (default: the first device that says it is a wheel)
//   wheel_pedals_device=SR-P      part of the pedals' name when they are a separate USB device
//   wheel_steering=X wheel_gas=Y wheel_brake=RZ   axes: X Y Z RX RY RZ S0 S1
//   wheel_rotation=900            the wheel's lock-to-lock rotation as set in its own software, in degrees
//   wheel_actions=10:FireForward RZ:Handbrake      game actions on wheel buttons or pedal axes, whatever the pad
//                                 configuration: Handbrake ChangeView Fire FireForward FireBackward Discard
//                                 SwitchPowerup RearView (input/WheelActions.h). A button with an action keeps no
//                                 default pad button.
//   wheel_steering_lock=360       lock-to-lock rotation that gives full steering in the game; when smaller than
//                                 wheel_rotation, force feedback also stops the wheel there (wheel_soft_lock=0: not)
//   wheel_buttons=A B X Y RB LB Back Start LS RS   pad button for wheel button 1, 2, ... ("-" for none); a word
//                                 "number:button" sets one button, e.g. "5:Up 24:Back 37:Start". Moza wheels default to
//                                 1:A 2:B 3:X 4:Y 5:Up 6:Right 7:Down 8:Left 13:LB 14:RB 24:Back 37:Start (their d-pad is buttons)
//   wheel_deadzone=0              steering dead zone, percent of full steering (default none)
//   wheel_linearity=1             steering response: the car gets input ^ this; below 1 reacts more around the centre
//   wheel_spring=30 wheel_damper=10                centering spring and damper, 0-100 on a squared scale, so low
//                                 values stay gentle on strong direct-drive bases (force feedback wheels)
//   wheel_log=1                   write wheel.log: every controller found, and axes, buttons and hat as they move
//
// Steering: the car physics squares its steering input (racingphysics Car::BeginIntegrate, steer * |steer|), which
// suits a thumbstick. The wheel's value is given as the square root, so the car's steering input follows the wheel's
// angle. The car then turns its wheels toward that input through a spring torque against resistance and speed-
// dependent limits (Car steering spring, CalculateSteerLimits), so small inputs move the car little; wheel_linearity
// below 1 makes the centre quicker. Pedals calibrate themselves: the end of the axis a pedal rests at when first read counts as released.
//
// Wheel models get their own defaults (Configure), which the settings above override:
//   Moza (ES wheel; MOZA's button numbering guide, X and Y as an R9 test found them): pedals Y and RZ, buttons
//     1:A 2:B 3:X 4:Y 5:Up 6:Right 7:Down 8:Left 13:LB 14:RB 24:Back 37:Start
//   Thrustmaster T300 (tested with T3PA pedals): rotation 1080, gas S0, brake Y, clutch RZ as handbrake, actions
//     10:FireForward 9:FireBackward 5:SwitchPowerup 7:ChangeView 8:Discard as a T300 owner set them

#ifndef INPUT_WHEELPC_H
#define INPUT_WHEELPC_H

#if defined(PLATFORM_PC)

#include <input/Pad360.h>
#include <input/DeviceManagerPC.h>
#include <input/WheelActions.h>
#include <system/misc/BlurRebuiltSettings.h>
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdarg.h>

namespace Input
{
namespace Blur2PCWheel
{
	struct State
	{
		float	mSteering;								// -1..1, already shaped for the car physics
		float	mGas;									// 0..1
		float	mBrake;									// 0..1
		float	mButtons[ C_Pad360::E_Button_Count ];	// 0 or 1
	};

	enum E_Axis { E_Axis_X, E_Axis_Y, E_Axis_Z, E_Axis_RX, E_Axis_RY, E_Axis_RZ, E_Axis_S0, E_Axis_S1, E_Axis_Count };
	static const char* const kAxisNames[ E_Axis_Count ] = { "X", "Y", "Z", "RX", "RY", "RZ", "S0", "S1" };
	static const int kMaxButtons = 128;	// DIJOYSTATE2
	static const LONG kRange = 10000;

	inline int ParseAxis( const char* pName, const int fallback )
	{
		for ( int i = 0; i < E_Axis_Count; i++ )
			if ( pName && _stricmp( pName, kAxisNames[ i ] ) == 0 )
				return i;
		return fallback;
	}

	inline int ParsePadButton( const char* pName )
	{
		static const struct { const char* mName; int mButton; } kNames[] =
		{
			{ "A", C_Pad360::E_Button_A }, { "B", C_Pad360::E_Button_B }, { "X", C_Pad360::E_Button_X }, { "Y", C_Pad360::E_Button_Y },
			{ "LB", C_Pad360::E_Button_LeftShoulder }, { "RB", C_Pad360::E_Button_RightShoulder },
			{ "LT", C_Pad360::E_Button_LeftTrigger }, { "RT", C_Pad360::E_Button_RightTrigger },
			{ "LS", C_Pad360::E_Button_LeftThumb }, { "RS", C_Pad360::E_Button_RightThumb },
			{ "Back", C_Pad360::E_Button_Back }, { "Start", C_Pad360::E_Button_Start },
			{ "Up", C_Pad360::E_Button_DPadUp }, { "Down", C_Pad360::E_Button_DPadDown },
			{ "Left", C_Pad360::E_Button_DPadLeft }, { "Right", C_Pad360::E_Button_DPadRight },
		};
		for ( size_t i = 0; i < sizeof( kNames ) / sizeof( kNames[ 0 ] ); i++ )
			if ( _stricmp( pName, kNames[ i ].mName ) == 0 )
				return kNames[ i ].mButton;
		return -1;
	}

	inline LONG AxisValue( const DIJOYSTATE2& state, const int axis )
	{
		switch ( axis )
		{
			case E_Axis_X:	return state.lX;
			case E_Axis_Y:	return state.lY;
			case E_Axis_Z:	return state.lZ;
			case E_Axis_RX:	return state.lRx;
			case E_Axis_RY:	return state.lRy;
			case E_Axis_RZ:	return state.lRz;
			case E_Axis_S0:	return state.rglSlider[ 0 ];
			case E_Axis_S1:	return state.rglSlider[ 1 ];
			default:		return 0;
		}
	}

	// one DirectInput device: the wheel, or separate pedals
	struct Device
	{
		LPDIRECTINPUTDEVICE8	mDevice;
		LPDIRECTINPUTEFFECT		mSpring;
		LPDIRECTINPUTEFFECT		mDamper;
		LPDIRECTINPUTEFFECT		mSoftLock;
		bool					mAcquired;
		int						mAcquireFails;
		DIJOYSTATE2				mState;
		DIJOYSTATE2				mLogged;
		char					mName[ MAX_PATH ];
	};

	class C_Wheel
	{
	public:
		static C_Wheel& Instance()
		{
			static C_Wheel s_wheel;
			return s_wheel;
		}

		//! Reads the wheel; false when there is none (or wheel=off).
		bool Read( C_DeviceManagerPC* pManager, State& out )
		{
			memset( &out, 0, sizeof( out ) );
			float* pActions = Blur2PCWheelActions::Values();
			for ( int i = 0; i < Blur2PCWheelActions::E_Action_Count; i++ )
				pActions[ i ] = 0.0f;
			if ( !m_Settings )
				ReadSettings();
			if ( m_Off || !pManager || !pManager->GetDirectInput() )
				return false;

			if ( !m_Wheel.mDevice )
			{
				// a controller search can take a moment, so: once at the start, then only to find a wheel that was
				// unplugged again (every 5 seconds); a wheel plugged in later needs a restart
				const DWORD now = GetTickCount();
				if ( m_LastSearch && ( !m_EverFound || now - m_LastSearch < 5000 ) )
					return false;
				m_LastSearch = now ? now : 1;
				Find( pManager );
				if ( !m_Wheel.mDevice )
				{
					if ( !m_EverFound )
						LogF( "no wheel found%s", m_WheelName[ 0 ] ? " with that wheel_device name" : " (no controller says it is a wheel: set wheel_device)" );
					return false;
				}
				m_EverFound = true;
			}

			if ( !Poll( pManager, m_Wheel ) )
				return false;
			Device& pedals = m_Pedals.mDevice ? m_Pedals : m_Wheel;
			if ( &pedals != &m_Wheel && !Poll( pManager, pedals ) )
				memset( &pedals.mState, 0, sizeof( pedals.mState ) );
			if ( !m_Wheel.mDevice )
				return false;	// unplugged while polling

			// steering: the wheel's angle over the in-game lock, the dead zone and response curve, then the square root
			// (see the top of this file), so the car gets |steering| ^ linearity
			float steering = (float)AxisValue( m_Wheel.mState, m_SteeringAxis ) / (float)kRange * m_SteeringScale;
			steering = steering < -1.0f ? -1.0f : ( steering > 1.0f ? 1.0f : steering );
			float amount = fabsf( steering );
			amount = amount <= m_DeadZone ? 0.0f : ( amount - m_DeadZone ) / ( 1.0f - m_DeadZone );
			if ( m_Linearity != 1.0f && amount > 0.0f )
				amount = powf( amount, m_Linearity );
			steering = steering < 0.0f ? -amount : amount;
			out.mSteering = steering < 0.0f ? -sqrtf( -steering ) : sqrtf( steering );
			if ( m_Log && fabsf( steering - m_LoggedSteering ) >= 0.1f )
			{
				LogF( "wheel %ld: the car steers %.2f", AxisValue( m_Wheel.mState, m_SteeringAxis ), steering );
				m_LoggedSteering = steering;
			}

			out.mGas = Pedal( pedals.mState, m_GasAxis );
			out.mBrake = Pedal( pedals.mState, m_BrakeAxis );

			for ( int i = 0; i < kMaxButtons; i++ )
			{
				if ( !( m_Wheel.mState.rgbButtons[ i ] & 0x80 ) )
					continue;
				if ( m_ButtonMap[ i ] >= 0 )
					out.mButtons[ m_ButtonMap[ i ] ] = 1.0f;
				if ( m_ButtonAction[ i ] >= 0 )
					pActions[ m_ButtonAction[ i ] ] = 1.0f;
			}
			for ( int axis = 0; axis < E_Axis_Count; axis++ )
			{
				if ( m_AxisAction[ axis ] < 0 )
					continue;
				const float pressed = Pedal( pedals.mState, axis );
				if ( pressed > pActions[ m_AxisAction[ axis ] ] )
					pActions[ m_AxisAction[ axis ] ] = pressed;
			}
			const DWORD pov = m_Wheel.mState.rgdwPOV[ 0 ];
			if ( LOWORD( pov ) != 0xFFFF )
			{
				if ( pov >= 31500 || pov <= 4500 )		out.mButtons[ C_Pad360::E_Button_DPadUp ] = 1.0f;
				if ( pov >= 4500 && pov <= 13500 )		out.mButtons[ C_Pad360::E_Button_DPadRight ] = 1.0f;
				if ( pov >= 13500 && pov <= 22500 )		out.mButtons[ C_Pad360::E_Button_DPadDown ] = 1.0f;
				if ( pov >= 22500 && pov <= 31500 )		out.mButtons[ C_Pad360::E_Button_DPadLeft ] = 1.0f;
			}

			if ( m_Log )
			{
				LogChanges( m_Wheel );
				if ( &pedals != &m_Wheel )
					LogChanges( pedals );
			}
			return true;
		}

	private:
		C_Wheel() : m_Settings( false ), m_Off( false ), m_Log( false ), m_EverFound( false ), m_LogLines( 0 ), m_LastSearch( 0 ), m_SteeringScale( 2.5f ),
			m_SteeringAxis( E_Axis_X ), m_GasAxis( E_Axis_Y ), m_BrakeAxis( E_Axis_RZ ), m_Spring( 30.0f ), m_Damper( 10.0f ),
			m_SoftLockBand( 0 ), m_LoggedSteering( 0.0f ), m_DeadZone( 0.0f ), m_Linearity( 1.0f ),
			m_UserSteeringAxis( -1 ), m_UserGasAxis( -1 ), m_UserBrakeAxis( -1 ), m_UserRotation( 0.0f ), m_Lock( 360.0f ), m_SoftLock( true ),
			m_HaveUserActions( false )
		{
			memset( &m_Wheel, 0, sizeof( m_Wheel ) );
			memset( &m_Pedals, 0, sizeof( m_Pedals ) );
			m_WheelName[ 0 ] = m_PedalsName[ 0 ] = m_Buttons[ 0 ] = m_Actions[ 0 ] = '\0';
			for ( int i = 0; i < kMaxButtons; i++ )
				m_ButtonMap[ i ] = m_ButtonAction[ i ] = -1;
			for ( int i = 0; i < E_Axis_Count; i++ )
			{
				m_AxisRest[ i ] = 0;
				m_AxisAction[ i ] = -1;
			}
		}

		void ReadSettings()
		{
			m_Settings = true;
			char value[ 256 ];
			m_Off = Blur2PCSettings::Read( "wheel", value, sizeof( value ) ) && ( _stricmp( value, "off" ) == 0 || strcmp( value, "0" ) == 0 );
			m_Log = Blur2PCSettings::Read( "wheel_log", value, sizeof( value ) ) && atoi( value ) != 0;
			if ( Blur2PCSettings::Read( "wheel_device", value, sizeof( value ) ) )
				strncpy_s( m_WheelName, value, _TRUNCATE );
			if ( Blur2PCSettings::Read( "wheel_pedals_device", value, sizeof( value ) ) )
				strncpy_s( m_PedalsName, value, _TRUNCATE );
			// the settings given; the wheel model's defaults fill the rest once it is found (Configure)
			m_UserSteeringAxis = ParseAxis( Blur2PCSettings::Read( "wheel_steering", value, sizeof( value ) ) ? value : NULL, -1 );
			m_UserGasAxis = ParseAxis( Blur2PCSettings::Read( "wheel_gas", value, sizeof( value ) ) ? value : NULL, -1 );
			m_UserBrakeAxis = ParseAxis( Blur2PCSettings::Read( "wheel_brake", value, sizeof( value ) ) ? value : NULL, -1 );
			if ( Blur2PCSettings::Read( "wheel_rotation", value, sizeof( value ) ) && atof( value ) >= 90.0 )
				m_UserRotation = (float)atof( value );
			if ( Blur2PCSettings::Read( "wheel_steering_lock", value, sizeof( value ) ) && atof( value ) >= 30.0 )
				m_Lock = (float)atof( value );

			// percent of the in-game steering range, and the response curve's exponent (1 straight, below 1 quicker
			// around the centre)
			if ( Blur2PCSettings::Read( "wheel_deadzone", value, sizeof( value ) ) )
				m_DeadZone = (float)atof( value ) / 100.0f;
			if ( m_DeadZone < 0.0f || m_DeadZone > 0.5f )
				m_DeadZone = 0.0f;
			if ( Blur2PCSettings::Read( "wheel_linearity", value, sizeof( value ) ) )
				m_Linearity = (float)atof( value );
			if ( m_Linearity < 0.2f || m_Linearity > 5.0f )
				m_Linearity = 1.0f;

			if ( Blur2PCSettings::Read( "wheel_spring", value, sizeof( value ) ) )
				m_Spring = (float)atof( value );
			if ( Blur2PCSettings::Read( "wheel_damper", value, sizeof( value ) ) )
				m_Damper = (float)atof( value );

			m_SoftLock = !( Blur2PCSettings::Read( "wheel_soft_lock", value, sizeof( value ) ) && atoi( value ) == 0 );
			if ( Blur2PCSettings::Read( "wheel_buttons", value, sizeof( value ) ) )
				strncpy_s( m_Buttons, value, _TRUNCATE );
			m_HaveUserActions = Blur2PCSettings::Read( "wheel_actions", value, sizeof( value ) );
			if ( m_HaveUserActions )
				strncpy_s( m_Actions, value, _TRUNCATE );

			if ( m_Log )
			{
				char path[ MAX_PATH ];
				Blur2PCSettings::GetFolder( path, MAX_PATH );
				strcat_s( path, MAX_PATH, "wheel.log" );
				FILE* pFile = NULL;
				if ( fopen_s( &pFile, path, "w" ) == 0 && pFile )
					fclose( pFile );
			}
		}

		void LogF( const char* fmt, ... )
		{
			if ( !m_Log || m_LogLines > 20000 )
				return;
			char path[ MAX_PATH ];
			Blur2PCSettings::GetFolder( path, MAX_PATH );
			strcat_s( path, MAX_PATH, "wheel.log" );
			FILE* pFile = NULL;
			if ( fopen_s( &pFile, path, "a" ) != 0 || !pFile )
				return;
			SYSTEMTIME now;
			GetLocalTime( &now );
			fprintf( pFile, "%02d:%02d:%02d.%03d ", now.wHour, now.wMinute, now.wSecond, now.wMilliseconds );
			va_list args;
			va_start( args, fmt );
			vfprintf( pFile, fmt, args );
			va_end( args );
			fputc( '\n', pFile );
			fclose( pFile );
			m_LogLines++;
		}

		struct FindContext
		{
			C_Wheel*		mWheel;
			_IDirectInput*	mInput;
			GUID			mWheelGuid;
			GUID			mPedalsGuid;
			char			mWheelFound[ MAX_PATH ];
			char			mPedalsFound[ MAX_PATH ];
			bool			mHaveWheel;
			bool			mHavePedals;
		};

		static bool NameMatches( const char* pName, const char* pPart )
		{
			char name[ MAX_PATH ], part[ MAX_PATH ];
			strncpy_s( name, pName, _TRUNCATE );
			strncpy_s( part, pPart, _TRUNCATE );
			_strlwr_s( name );
			_strlwr_s( part );
			return strstr( name, part ) != NULL;
		}

		static BOOL CALLBACK EnumDevice( LPCDIDEVICEINSTANCE pInstance, LPVOID pParam )
		{
			FindContext& context = *(FindContext*)pParam;
			C_Wheel& wheel = *context.mWheel;
			const BYTE type = GET_DIDEVICE_TYPE( pInstance->dwDevType );
			wheel.LogF( "controller: \"%s\" type %u%s", pInstance->tszProductName, (unsigned)type, type == DI8DEVTYPE_DRIVING ? " (wheel)" : "" );

			const bool wheelByName = wheel.m_WheelName[ 0 ] && NameMatches( pInstance->tszProductName, wheel.m_WheelName );
			if ( !context.mHaveWheel && ( wheelByName || ( !wheel.m_WheelName[ 0 ] && type == DI8DEVTYPE_DRIVING ) ) )
			{
				context.mWheelGuid = pInstance->guidInstance;
				strncpy_s( context.mWheelFound, pInstance->tszProductName, _TRUNCATE );
				context.mHaveWheel = true;
			}
			else if ( !context.mHavePedals && wheel.m_PedalsName[ 0 ] && NameMatches( pInstance->tszProductName, wheel.m_PedalsName ) )
			{
				context.mPedalsGuid = pInstance->guidInstance;
				strncpy_s( context.mPedalsFound, pInstance->tszProductName, _TRUNCATE );
				context.mHavePedals = true;
			}
			return DIENUM_CONTINUE;
		}

		void Find( C_DeviceManagerPC* pManager )
		{
			FindContext context;
			memset( &context, 0, sizeof( context ) );
			context.mWheel = this;
			context.mInput = pManager->GetDirectInput();
			context.mInput->EnumDevices( DI8DEVCLASS_GAMECTRL, EnumDevice, &context, DIEDFL_ATTACHEDONLY );
			if ( !context.mHaveWheel )
				return;
			if ( !Open( pManager, context.mWheelGuid, context.mWheelFound, m_Wheel ) )
				return;
			LogF( "using wheel \"%s\"", context.mWheelFound );
			Configure( context.mWheelFound );
			if ( context.mHavePedals && Open( pManager, context.mPedalsGuid, context.mPedalsFound, m_Pedals ) )
				LogF( "using pedals \"%s\"", context.mPedalsFound );
			else if ( m_PedalsName[ 0 ] )
				LogF( "pedals \"%s\" not found, reading the pedals from the wheel", m_PedalsName );
		}

		// the wheel model's defaults under the settings given
		void Configure( const char* pWheelName )
		{
			float rotation = 900.0f;
			int gas = E_Axis_Y, brake = E_Axis_RZ;
			const char* pButtons = "A B X Y RB LB Back Start LS RS";
			const char* pActions = "";
			if ( NameMatches( pWheelName, "moza" ) )
				pButtons = "1:A 2:B 3:X 4:Y 5:Up 6:Right 7:Down 8:Left 13:LB 14:RB 24:Back 37:Start";
			else if ( NameMatches( pWheelName, "t300" ) )
			{
				rotation = 1080.0f;	// the T300's default rotation
				gas = E_Axis_S0;
				brake = E_Axis_Y;
				pActions = "RZ:Handbrake 10:FireForward 9:FireBackward 5:SwitchPowerup 7:ChangeView 8:Discard";
			}

			m_SteeringAxis = m_UserSteeringAxis >= 0 ? m_UserSteeringAxis : E_Axis_X;
			m_GasAxis = m_UserGasAxis >= 0 ? m_UserGasAxis : gas;
			m_BrakeAxis = m_UserBrakeAxis >= 0 ? m_UserBrakeAxis : brake;
			if ( m_UserRotation > 0.0f )
				rotation = m_UserRotation;
			m_SteeringScale = rotation / m_Lock;
			// the soft lock: a stiff spring outside the in-game lock (DICONDITION dead band, in axis units)
			m_SoftLockBand = ( m_SoftLock && m_Lock < rotation - 1.0f ) ? (LONG)( (float)DI_FFNOMINALMAX * m_Lock / rotation ) : 0;

			MapActions( m_HaveUserActions ? m_Actions : pActions );
			MapButtons( m_Buttons[ 0 ] ? m_Buttons : pButtons, m_Buttons[ 0 ] == '\0' );

			LogF( "steering %s, gas %s, brake %s; wheel rotation %.0f, full steering at %.0f lock to lock%s",
				kAxisNames[ m_SteeringAxis ], kAxisNames[ m_GasAxis ], kAxisNames[ m_BrakeAxis ], rotation, m_Lock,
				m_SoftLockBand ? ", soft lock there" : "" );
			LogF( "buttons: %s", m_Buttons[ 0 ] ? m_Buttons : pButtons );
			LogF( "actions: %s", m_HaveUserActions ? m_Actions : ( pActions[ 0 ] ? pActions : "(none)" ) );
		}

		// wheel_actions words: "button:Action" or "axis:Action"
		void MapActions( const char* pText )
		{
			for ( int i = 0; i < kMaxButtons; i++ )
				m_ButtonAction[ i ] = -1;
			for ( int i = 0; i < E_Axis_Count; i++ )
				m_AxisAction[ i ] = -1;
			char text[ 512 ];
			strncpy_s( text, pText, _TRUNCATE );
			char* pContext = NULL;
			for ( char* pWord = strtok_s( text, " ,", &pContext ); pWord; pWord = strtok_s( NULL, " ,", &pContext ) )
			{
				char* pColon = strchr( pWord, ':' );
				if ( !pColon )
					continue;
				*pColon = '\0';
				const int action = Blur2PCWheelActions::ParseAction( pColon + 1 );
				const int axis = ParseAxis( pWord, -1 );
				const int button = atoi( pWord ) - 1;
				if ( action < 0 )
					LogF( "wheel_actions: unknown action %s", pColon + 1 );
				else if ( axis >= 0 )
					m_AxisAction[ axis ] = action;
				else if ( button >= 0 && button < kMaxButtons )
					m_ButtonAction[ button ] = action;
			}
		}

		// wheel_buttons words: positional ("A" for the next button) or "number:button". Defaults leave out the buttons
		// that have an action.
		void MapButtons( const char* pText, const bool defaults )
		{
			for ( int i = 0; i < kMaxButtons; i++ )
				m_ButtonMap[ i ] = -1;
			char buttons[ 512 ];
			strncpy_s( buttons, pText, _TRUNCATE );
			int index = 0;
			char* pContext = NULL;
			for ( char* pWord = strtok_s( buttons, " ,", &pContext ); pWord; pWord = strtok_s( NULL, " ,", &pContext ) )
			{
				if ( char* pColon = strchr( pWord, ':' ) )
				{
					*pColon = '\0';
					index = atoi( pWord ) - 1;
					pWord = pColon + 1;
				}
				if ( index >= 0 && index < kMaxButtons && !( defaults && m_ButtonAction[ index ] >= 0 ) )
					m_ButtonMap[ index ] = ParsePadButton( pWord );
				index++;
			}
		}

		static BOOL CALLBACK SetAxisRange( LPCDIDEVICEOBJECTINSTANCE pObject, LPVOID pParam )
		{
			DIPROPRANGE range;
			range.diph.dwSize = sizeof( DIPROPRANGE );
			range.diph.dwHeaderSize = sizeof( DIPROPHEADER );
			range.diph.dwHow = DIPH_BYID;
			range.diph.dwObj = pObject->dwType;
			range.lMin = -kRange;
			range.lMax = kRange;
			( (LPDIRECTINPUTDEVICE8)pParam )->SetProperty( DIPROP_RANGE, &range.diph );
			return DIENUM_CONTINUE;
		}

		bool Open( C_DeviceManagerPC* pManager, const GUID& guid, const char* pName, Device& device )
		{
			if ( FAILED( pManager->GetDirectInput()->CreateDevice( guid, &device.mDevice, NULL ) ) || !device.mDevice )
			{
				LogF( "could not open \"%s\"", pName );
				device.mDevice = NULL;
				return false;
			}
			strncpy_s( device.mName, pName, _TRUNCATE );
			device.mDevice->SetDataFormat( &c_dfDIJoystick2 );
			// force feedback needs exclusive access; background keeps the centering when another window is in front
			HWND window = pManager->GetWindowHandle();
			if ( FAILED( device.mDevice->SetCooperativeLevel( window, DISCL_EXCLUSIVE | DISCL_BACKGROUND ) ) &&
				FAILED( device.mDevice->SetCooperativeLevel( window, DISCL_EXCLUSIVE | DISCL_FOREGROUND ) ) )
				device.mDevice->SetCooperativeLevel( window, DISCL_NONEXCLUSIVE | DISCL_BACKGROUND );
			device.mDevice->EnumObjects( SetAxisRange, device.mDevice, DIDFT_AXIS );
			return true;
		}

		void StartCentering( Device& device )
		{
			DIDEVCAPS caps;
			caps.dwSize = sizeof( caps );
			if ( FAILED( device.mDevice->GetCapabilities( &caps ) ) || !( caps.dwFlags & DIDC_FORCEFEEDBACK ) )
				return;

			DIPROPDWORD autoCenter;
			autoCenter.diph.dwSize = sizeof( DIPROPDWORD );
			autoCenter.diph.dwHeaderSize = sizeof( DIPROPHEADER );
			autoCenter.diph.dwObj = 0;
			autoCenter.diph.dwHow = DIPH_DEVICE;
			autoCenter.dwData = DIPROPAUTOCENTER_OFF;
			device.mDevice->SetProperty( DIPROP_AUTOCENTER, &autoCenter.diph );

			device.mSpring = CreateCondition( device, GUID_Spring, m_Spring, 0 );
			device.mDamper = CreateCondition( device, GUID_Damper, m_Damper, 0 );
			if ( m_SoftLockBand )
				device.mSoftLock = CreateCondition( device, GUID_Spring, 100.0f, m_SoftLockBand );
			if ( !device.mSpring && !device.mDamper && !device.mSoftLock )
			{
				// no condition effects: the device's own centering spring
				autoCenter.dwData = DIPROPAUTOCENTER_ON;
				device.mDevice->SetProperty( DIPROP_AUTOCENTER, &autoCenter.diph );
				LogF( "no spring effect on \"%s\", using its own centering", device.mName );
			}
			else
				LogF( "centering on \"%s\": spring %.1f, damper %.1f%s", device.mName, m_Spring, m_Damper,
					m_SoftLockBand ? ( device.mSoftLock ? ", soft lock" : ", no soft lock (effect refused)" ) : "" );
		}

		// percent 0-100 on a squared scale: 10 gives 1% of the device's force, 30 gives 9%
		LPDIRECTINPUTEFFECT CreateCondition( Device& device, REFGUID effectGuid, float percent, const LONG deadBand )
		{
			if ( percent <= 0.0f )
				return NULL;
			const float fraction = ( percent > 100.0f ? 100.0f : percent ) / 100.0f;
			LONG coefficient = (LONG)( fraction * fraction * (float)DI_FFNOMINALMAX );
			if ( coefficient < 1 )
				coefficient = 1;
			DICONDITION condition;
			memset( &condition, 0, sizeof( condition ) );
			condition.lPositiveCoefficient = coefficient;
			condition.lNegativeCoefficient = coefficient;
			condition.lDeadBand = deadBand > DI_FFNOMINALMAX ? DI_FFNOMINALMAX : deadBand;
			condition.dwPositiveSaturation = DI_FFNOMINALMAX;
			condition.dwNegativeSaturation = DI_FFNOMINALMAX;
			DWORD axes[ 1 ] = { DIJOFS_X };
			LONG direction[ 1 ] = { 0 };
			DIEFFECT effect;
			memset( &effect, 0, sizeof( effect ) );
			effect.dwSize = sizeof( DIEFFECT );
			effect.dwFlags = DIEFF_CARTESIAN | DIEFF_OBJECTOFFSETS;
			effect.dwDuration = INFINITE;
			effect.dwGain = DI_FFNOMINALMAX;
			effect.dwTriggerButton = DIEB_NOTRIGGER;
			effect.cAxes = 1;
			effect.rgdwAxes = axes;
			effect.rglDirection = direction;
			effect.cbTypeSpecificParams = sizeof( DICONDITION );
			effect.lpvTypeSpecificParams = &condition;
			LPDIRECTINPUTEFFECT pEffect = NULL;
			if ( FAILED( device.mDevice->CreateEffect( effectGuid, &effect, &pEffect, NULL ) ) )
				return NULL;
			pEffect->Start( 1, 0 );
			return pEffect;
		}

		bool Poll( C_DeviceManagerPC* pManager, Device& device )
		{
			if ( !device.mAcquired )
			{
				if ( FAILED( device.mDevice->Acquire() ) )
				{
					// another program may hold the device exclusively: after about two seconds, share it (no centering)
					if ( ++device.mAcquireFails == 120 )
					{
						device.mDevice->SetCooperativeLevel( pManager->GetWindowHandle(), DISCL_NONEXCLUSIVE | DISCL_BACKGROUND );
						LogF( "\"%s\" is in use by another program; reading it without force feedback", device.mName );
					}
					return false;
				}
				device.mAcquired = true;
				if ( &device == &m_Wheel )
				{
					if ( !device.mSpring && !device.mDamper && !device.mSoftLock )
						StartCentering( device );
					else
					{
						if ( device.mSpring ) device.mSpring->Start( 1, 0 );
						if ( device.mDamper ) device.mDamper->Start( 1, 0 );
						if ( device.mSoftLock ) device.mSoftLock->Start( 1, 0 );
					}
				}
			}
			device.mDevice->Poll();
			const HRESULT result = device.mDevice->GetDeviceState( sizeof( DIJOYSTATE2 ), &device.mState );
			if ( result == DIERR_INPUTLOST || result == DIERR_NOTACQUIRED )
			{
				device.mAcquired = false;
				return false;
			}
			if ( FAILED( result ) )
			{
				// unplugged: look for it again later
				LogF( "lost \"%s\"", device.mName );
				Close( m_Pedals );
				Close( m_Wheel );
				return false;
			}
			return true;
		}

		void Close( Device& device )
		{
			if ( device.mSpring ) device.mSpring->Release();
			if ( device.mDamper ) device.mDamper->Release();
			if ( device.mSoftLock ) device.mSoftLock->Release();
			if ( device.mDevice )
			{
				device.mDevice->Unacquire();
				device.mDevice->Release();
			}
			memset( &device, 0, sizeof( device ) );
			for ( int i = 0; i < E_Axis_Count; i++ )
				m_AxisRest[ i ] = 0;
		}

		// 0 released .. 1 pressed. The end a pedal rests at is taken from its first clear reading.
		float Pedal( const DIJOYSTATE2& state, const int axis )
		{
			const LONG value = AxisValue( state, axis );
			LONG& rest = m_AxisRest[ axis ];
			if ( rest == 0 )
			{
				if ( value > kRange / 2 )
					rest = kRange;
				else if ( value < -kRange / 2 )
					rest = -kRange;
				else
					return 0.0f;	// not reported yet, or resting in the middle
				LogF( "pedal %s rests at %s", kAxisNames[ axis ], rest > 0 ? "the top" : "the bottom" );
			}
			float pressed = (float)( rest > 0 ? rest - value : value - rest ) / (float)( 2 * kRange );
			if ( pressed < 0.02f )
				return 0.0f;
			return pressed > 1.0f ? 1.0f : pressed;
		}

		void LogChanges( Device& device )
		{
			const DIJOYSTATE2& state = device.mState;
			DIJOYSTATE2& logged = device.mLogged;
			for ( int axis = 0; axis < E_Axis_Count; axis++ )
			{
				const LONG value = AxisValue( state, axis );
				LONG& last = axis < 6 ? ( &logged.lX )[ axis ] : logged.rglSlider[ axis - 6 ];
				if ( labs( value - last ) > kRange / 10 )
				{
					LogF( "\"%s\" axis %s = %ld", device.mName, kAxisNames[ axis ], value );
					last = value;
				}
			}
			for ( int i = 0; i < kMaxButtons; i++ )
				if ( ( state.rgbButtons[ i ] & 0x80 ) != ( logged.rgbButtons[ i ] & 0x80 ) )
				{
					LogF( "\"%s\" button %d %s", device.mName, i + 1, ( state.rgbButtons[ i ] & 0x80 ) ? "pressed" : "released" );
					logged.rgbButtons[ i ] = state.rgbButtons[ i ];
				}
			if ( state.rgdwPOV[ 0 ] != logged.rgdwPOV[ 0 ] )
			{
				LogF( "\"%s\" hat %s", device.mName, LOWORD( state.rgdwPOV[ 0 ] ) == 0xFFFF ? "centred" : "moved" );
				logged.rgdwPOV[ 0 ] = state.rgdwPOV[ 0 ];
			}
		}

		bool	m_Settings;
		bool	m_Off;
		bool	m_Log;
		bool	m_EverFound;
		int		m_LogLines;
		DWORD	m_LastSearch;
		char	m_WheelName[ 128 ];
		char	m_PedalsName[ 128 ];
		float	m_SteeringScale;
		int		m_SteeringAxis;
		int		m_GasAxis;
		int		m_BrakeAxis;
		LONG	m_AxisRest[ E_Axis_Count ];
		float	m_Spring;
		float	m_Damper;
		LONG	m_SoftLockBand;
		float	m_LoggedSteering;
		float	m_DeadZone;
		float	m_Linearity;
		char	m_Buttons[ 512 ];
		int		m_ButtonMap[ kMaxButtons ];
		int		m_ButtonAction[ kMaxButtons ];
		int		m_AxisAction[ E_Axis_Count ];
		int		m_UserSteeringAxis;
		int		m_UserGasAxis;
		int		m_UserBrakeAxis;
		float	m_UserRotation;
		float	m_Lock;
		bool	m_SoftLock;
		bool	m_HaveUserActions;
		char	m_Actions[ 512 ];
		Device	m_Wheel;
		Device	m_Pedals;
	};
}
}

#endif // PLATFORM_PC

#endif // INPUT_WHEELPC_H
