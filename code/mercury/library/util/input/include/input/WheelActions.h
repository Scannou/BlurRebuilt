// [Blur2PC] Not retail: game actions on steering wheel buttons and pedals.
//
// Pad buttons do different things in each controller configuration of the Options menu, so a wheel can also give
// game actions directly: wheel_actions in BlurRebuilt.ini ("10:FireForward RZ:Handbrake", see input/WheelPC.h).
// WheelPC.h writes each action's value once per input update; Game::SetupAmaxUserControlsPC (GameControls.cpp) adds a
// C_ButtonInputFromWheelAction for each action beside the keyboard and pad inputs. No Windows headers here, so game
// libraries can include it.

#ifndef INPUT_WHEELACTIONS_H
#define INPUT_WHEELACTIONS_H

#include <input/GameInput.h>
#include <input/DeviceManager.h>
#include <string.h>

namespace Input
{
namespace Blur2PCWheelActions
{
	enum E_Action
	{
		E_Action_Handbrake,
		E_Action_ChangeView,
		E_Action_Fire,
		E_Action_FireForward,
		E_Action_FireBackward,
		E_Action_Discard,
		E_Action_SwitchPowerup,
		E_Action_RearView,
		E_Action_Count
	};

	static const char* const kActionNames[ E_Action_Count ] =
	{
		"Handbrake", "ChangeView", "Fire", "FireForward", "FireBackward", "Discard", "SwitchPowerup", "RearView"
	};

	//! The actions' current values, 0..1 (one instance across libraries: inline function static)
	inline float* Values()
	{
		static float s_values[ E_Action_Count ];
		return s_values;
	}

	inline int ParseAction( const char* pName )
	{
		for ( int i = 0; i < E_Action_Count; i++ )
			if ( pName && _stricmp( pName, kActionNames[ i ] ) == 0 )
				return i;
		return -1;
	}

	//! A game button's input from a wheel action; reports a pad, so the on-screen prompts show pad buttons
	class C_ButtonInputFromWheelAction : public C_ButtonInput
	{
	public:
		C_ButtonInputFromWheelAction( const int action ) : m_Action( action ) {}

		const F32 GetValue() const
		{
			return ( m_Action >= 0 && m_Action < E_Action_Count ) ? Values()[ m_Action ] : 0.0f;
		}

		const F32 GetValueAndDevice( S32* pDevice ) const
		{
			if ( pDevice )
				*pDevice = E_Device_Pad360;
			return GetValue();
		}

	private:
		const int m_Action;
	};
}
}

#endif // INPUT_WHEELACTIONS_H
