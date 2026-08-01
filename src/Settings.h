#pragma once

#include "PCH.h"

enum class ActionType : std::uint32_t
{
	WalkForward = 0,
	WalkBackward,
	WalkLeft,
	WalkRight,
	RunForward,
	RunBackward,
	RunLeft,
	RunRight,
	SprintForward,
	SneakWalkForward,
	SneakWalkBackward,
	SneakWalkLeft,
	SneakWalkRight,
	SneakRunForward,
	SneakRunBackward,
	SneakRunLeft,
	SneakRunRight,
	Jump,
	Land,
	Sneak,
	UnSneak,
	TakingHit,
	Headshot,
	Hitting,
	FireSemi,
	FireAutoStart,
	FireAutoLoop,
	FireAutoStop,
	ADSEnter,
	ADSExit,
	kTotal
};

struct ActionSettings
{
	bool enabled{ true };
	float multiplier{ 1.0f };
	float blendTime{ 0.1f };
	float stiffness{ 100.0f };
	float damping{ 8.0f };
	float positionStrength{ 5.0f };
	float rotationStrength{ 3.0f };
	float impulseX{ 0.0f };
	float impulseY{ 0.0f };
	float impulseZ{ 0.0f };
	float rotImpulseX{ 0.0f };
	float rotImpulseY{ 0.0f };
	float rotImpulseZ{ 0.0f };

	void Load(CSimpleIniA& a_ini, const char* a_section);
	static ActionSettings Blend(const ActionSettings& a_lhs, const ActionSettings& a_rhs, float a_t);
};

struct ADSDampeningSettings
{
	bool enabled{ true };
	// Seconds to blend dampening in/out when ADS toggles. Keeps transitions smooth.
	float blendTime{ 0.18f };
	// Per-category scale: 1.0 = full motion in ADS, 0.0 = fully suppressed.
	// Applied to each spring's contribution to the camera offset BEFORE aggregation,
	// so it also dampens any in-flight residual oscillation the moment ADS engages.
	float idleScale{ 0.15f };       // ambient breathing/sway sin wave
	float movementScale{ 0.45f };   // walk / run / sprint
	float sneakScale{ 0.85f };      // sneak / un-sneak transitions
	float jumpScale{ 0.55f };       // jump / land
	float fireScale{ 0.85f };       // firing recoil (stacks with FireSettings.adsMultiplier)
	float hitScale{ 0.80f };        // taking hit / melee hit
	// Extra multiplier applied on top of all per-category scales when scoped
	// (e.g. 0.55 = halve everything further when zoomed through a scope).
	float scopedExtraScale{ 0.55f };

	void Load(CSimpleIniA& a_ini);
};

// Procedural ADS transition motion — a bell-shaped envelope is evaluated over
// the duration of the ADS animation and produces direct pos/rot offsets.
// This is independent of the impulse spring fired at the start of the transition.
struct ADSTransitionCurveSettings
{
	bool enabled{ false };

	// Curve shape:
	// 0 = Sine      — sin(pi*t) bell, smooth and symmetric
	// 1 = EaseInOut — cubic hermite bell, eases in and out
	// 2 = Bounce    — rises, slight overshoot at peak, returns to 0
	// 3 = Overshoot — peaks above 1 then dips below 0 before settling
	int curveType{ 0 };

	// Peak additive offsets at the envelope peak (bone-local: X=lateral, Y=forward, Z=vertical)
	float peakOffsetX{ 0.0f };
	float peakOffsetY{ 0.0f };
	float peakOffsetZ{ 0.0f };

	// Peak additive rotations (degrees, mapped via same axis convention as impulse rotations)
	float peakRotPitch{ 0.0f };
	float peakRotYaw{ 0.0f };
	float peakRotRoll{ 0.0f };

	// Where in [0,1] the peak occurs (0.5 = midpoint, 0.0 = start, 1.0 = end)
	float peakPosition{ 0.5f };

	// Asymmetry: positive = peak earlier, negative = peak later (range -1 to 1)
	float asymmetry{ 0.0f };

	// Duration of the envelope in seconds (0 = use weapon's sighted transition time)
	float duration{ 0.0f };
};

struct VignetteSettings
{
	// The vignette is a single darkening texture (ImGui overlay); its edges are
	// already fully opaque at full strength, so intensity is a straight 0..1
	// opacity. (The old multi-overlay "layers" scheme that let intensity exceed
	// 1.0 by stacking Scaleform movies is gone.)
	static constexpr float kMaxIntensity = 1.0f;

	bool enabled{ true };
	bool sneakEnabled{ true };
	bool adsEnabled{ true };
	float sneakIntensity{ 0.5f };
	float adsIntensity{ 0.3f };
	float blendInTime{ 0.1f };
	float blendOutTime{ 0.15f };

	void Load(CSimpleIniA& a_ini);
};

// Camera shake while crouch-sliding. This is an FPGunplayOverhaul integration:
// that plugin adds the runtime keyword "AnimsCrouchSlideKeyword" to the player
// NPC for the duration of its crouch-slide, and we rumble the camera while the
// keyword is present. The whole feature (menu section included) is inert when
// FPGunplayOverhaul.dll is not loaded.
struct CrouchSlideShakeSettings
{
	bool enabled{ true };
	// Master amplitude multiplier applied to both position and rotation shake.
	float intensity{ 0.3f };
	// Shake speed in cycles per second (the axes use detuned multiples of this
	// so the rumble never settles into a visible repeating pattern).
	float frequency{ 12.0f };
	// Peak positional wobble in bone-local units (idle noise uses ~0.02;
	// a slide rumble should be clearly stronger than breathing sway).
	float posAmplitude{ 0.07f };
	// Peak rotational wobble in degrees.
	float rotAmplitude{ 0.78f };
	// Seconds to ramp the shake in when the slide starts / out when it ends.
	float blendInTime{ 0.15f };
	float blendOutTime{ 0.15f };

	void Load(CSimpleIniA& a_ini);
};

struct FireSettings
{
	bool enabled{ true };
	float semiMinInterval{ 0.045f };
	float autoLoopInterval{ 0.075f };
	float autoRampSeconds{ 0.65f };
	float autoMaxMultiplier{ 1.8f };
	float autoStopGraceSeconds{ 0.12f };
	float adsMultiplier{ 0.72f };
	float scopedMultiplier{ 0.55f };
	float automaticWeaponMultiplier{ 0.85f };
	float pistolMultiplier{ 0.9f };
	float rifleMultiplier{ 1.0f };
	float shotgunMultiplier{ 1.25f };
	float heavyMultiplier{ 1.15f };
	float energyMultiplier{ 0.9f };

	void Load(CSimpleIniA& a_ini);
};

class Settings
{
public:
	static Settings* GetSingleton()
	{
		static Settings singleton;
		return &singleton;
	}

	void Load();
	void Save();
	void CheckForReload(float a_delta);

	[[nodiscard]] std::uint32_t GetVersion() const { return settingsVersion; }
	void MarkDirty() { ++settingsVersion; }
	[[nodiscard]] bool IsEditMode() const { return editMode; }
	void SetEditMode(bool a_enabled) { editMode = a_enabled; MarkDirty(); }
	[[nodiscard]] ActionSettings& GetActionSettings(ActionType a_type, bool a_weaponDrawn);
	[[nodiscard]] const ActionSettings& GetActionSettings(ActionType a_type, bool a_weaponDrawn) const;
	[[nodiscard]] static const char* GetActionName(ActionType a_type);

	bool enabled{ true };
	float globalIntensity{ 3.0f };
	float smoothingFactor{ 0.05f };
	bool resetOnPause{ false };
	int springSubsteps{ 2 };

	bool weaponDrawnEnabled{ true };
	bool weaponHolsteredEnabled{ true };
	float weaponDrawnMult{ 3.0f };
	float weaponHolsteredMult{ 2.75f };

	bool speedBasedBlending{ true };
	float walkToRunGracePeriod{ 0.15f };

	bool scaleJumpByAirTime{ true };
	float jumpMinAirTime{ 0.15f };
	float jumpMaxAirTimeScale{ 2.0f };
	float landBaseScale{ 0.4f };
	float landAirTimeScale{ 1.25f };

	float settleDelay{ 0.1f };
	float settleSpeed{ 3.0f };
	float settleDampingMult{ 2.0f };

	bool idleNoiseEnabledDrawn{ true };
	float idleNoisePosAmpXDrawn{ 0.016f };
	float idleNoisePosAmpYDrawn{ 0.018f };
	float idleNoisePosAmpZDrawn{ 0.02f };
	float idleNoiseRotAmpXDrawn{ 0.25f };
	float idleNoiseRotAmpYDrawn{ 0.15f };
	float idleNoiseRotAmpZDrawn{ 0.2f };
	float idleNoiseFrequencyDrawn{ 0.25f };

	bool idleNoiseEnabledHolstered{ true };
	float idleNoisePosAmpXHolstered{ 0.023f };
	float idleNoisePosAmpYHolstered{ 0.027f };
	float idleNoisePosAmpZHolstered{ 0.03f };
	float idleNoiseRotAmpXHolstered{ 0.15f };
	float idleNoiseRotAmpYHolstered{ 0.19f };
	float idleNoiseRotAmpZHolstered{ 0.22f };
	float idleNoiseFrequencyHolstered{ 0.3f };
	float idleNoiseBlendTime{ 0.85f };
	bool dialogueDisableIdleNoise{ true };

	// Sprint FOV disabled
	// bool sprintFovEnabled{ false };
	// float sprintFovDelta{ 12.0f };
	// float sprintFovBlendSpeed{ 1.7f };

	bool fovPunchHitEnabled{ true };
	bool fovPunchFireEnabled{ true };
	float fovPunchHitStrength{ 4.5f };
	float fovPunchFireStrength{ 3.5f };
	float fovPunchDuration{ 0.2f };

	// Randomizes the TakingHit impulse direction and magnitude each time it
	// fires. At 0 every hit plays the same configured impulse; at 1.0 each
	// axis is randomly scattered, producing a chaotic violent-shake feel
	// (ideal for sustained automatic weapon fire).
	float hitRandomization{ 0.8f };

	// When entering or exiting ADS, multiply all spring velocities and offsets
	// by this factor to clear residual sway so it doesn't carry into the aimed view.
	bool adsTransitionDampenEnabled{ true };
	float adsTransitionDampenFactor{ 0.3f };

	// Procedural bell-curve envelope applied over the ADS animation duration.
	// Evaluated each frame and added directly to pending camera pos/rot.
	ADSTransitionCurveSettings adsEnterCurve;
	ADSTransitionCurveSettings adsExitCurve;

	bool debugLogging{ false };
	bool debugOnScreen{ false };
	bool enableHotReload{ false };
	float hotReloadIntervalSec{ 5.0f };

	FireSettings fire;
	ADSDampeningSettings adsDampening;
	VignetteSettings vignette;
	CrouchSlideShakeSettings crouchSlideShake;

private:
	Settings();

	void LoadActionSet(CSimpleIniA& a_ini, bool a_drawn);
	void InitializeDefaults();

	std::array<ActionSettings, static_cast<std::size_t>(ActionType::kTotal)> drawnActions;
	std::array<ActionSettings, static_cast<std::size_t>(ActionType::kTotal)> holsteredActions;
	std::filesystem::file_time_type lastWriteTime{};
	float reloadTimer{ 0.0f };
	std::uint32_t settingsVersion{ 0 };
	bool editMode{ false };
};
