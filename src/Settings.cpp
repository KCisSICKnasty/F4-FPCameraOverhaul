#include "Settings.h"

namespace
{
	constexpr auto INI_PATH = L"Data/F4SE/Plugins/FPCameraOverhaul.ini";
	constexpr auto LOCAL_INI_PATH = L"FPCameraOverhaul.ini";

	constexpr std::array<const char*, static_cast<std::size_t>(ActionType::kTotal)> ACTION_NAMES{
		"WalkForward",
		"WalkBackward",
		"WalkLeft",
		"WalkRight",
		"RunForward",
		"RunBackward",
		"RunLeft",
		"RunRight",
		"SprintForward",
		"SneakWalkForward",
		"SneakWalkBackward",
		"SneakWalkLeft",
		"SneakWalkRight",
		"SneakRunForward",
		"SneakRunBackward",
		"SneakRunLeft",
		"SneakRunRight",
		"Jump",
		"Land",
		"Sneak",
		"UnSneak",
		"TakingHit",
		"Headshot",
		"Hitting",
		"FireSemi",
		"FireAutoStart",
		"FireAutoLoop",
		"FireAutoStop",
		"ADSEnter",
		"ADSExit",
	};

	float GetFloat(CSimpleIniA& a_ini, const char* a_section, const char* a_key, float a_default)
	{
		return static_cast<float>(a_ini.GetDoubleValue(a_section, a_key, a_default));
	}

	bool IniExists(const wchar_t* a_path)
	{
		std::error_code ec;
		return std::filesystem::exists(a_path, ec);
	}

	void SaveAction(CSimpleIniA& a_ini, const char* a_section, const ActionSettings& a_action)
	{
		a_ini.SetBoolValue(a_section, "bEnabled", a_action.enabled);
		a_ini.SetDoubleValue(a_section, "fMultiplier", a_action.multiplier);
		a_ini.SetDoubleValue(a_section, "fBlendTime", a_action.blendTime);
		a_ini.SetDoubleValue(a_section, "fStiffness", a_action.stiffness);
		a_ini.SetDoubleValue(a_section, "fDamping", a_action.damping);
		a_ini.SetDoubleValue(a_section, "fPositionStrength", a_action.positionStrength);
		a_ini.SetDoubleValue(a_section, "fRotationStrength", a_action.rotationStrength);
		a_ini.SetDoubleValue(a_section, "fImpulseX", a_action.impulseX);
		a_ini.SetDoubleValue(a_section, "fImpulseY", a_action.impulseY);
		a_ini.SetDoubleValue(a_section, "fImpulseZ", a_action.impulseZ);
		a_ini.SetDoubleValue(a_section, "fRotImpulseX", a_action.rotImpulseX);
		a_ini.SetDoubleValue(a_section, "fRotImpulseY", a_action.rotImpulseY);
		a_ini.SetDoubleValue(a_section, "fRotImpulseZ", a_action.rotImpulseZ);
	}
}

void ActionSettings::Load(CSimpleIniA& a_ini, const char* a_section)
{
	enabled = a_ini.GetBoolValue(a_section, "bEnabled", enabled);
	multiplier = std::clamp(GetFloat(a_ini, a_section, "fMultiplier", multiplier), 0.0f, 10.0f);
	blendTime = std::clamp(GetFloat(a_ini, a_section, "fBlendTime", blendTime), 0.0f, 1.0f);
	stiffness = std::clamp(GetFloat(a_ini, a_section, "fStiffness", stiffness), 1.0f, 1000.0f);
	damping = std::clamp(GetFloat(a_ini, a_section, "fDamping", damping), 0.0f, 200.0f);
	positionStrength = std::clamp(GetFloat(a_ini, a_section, "fPositionStrength", positionStrength), 0.0f, 100.0f);
	rotationStrength = std::clamp(GetFloat(a_ini, a_section, "fRotationStrength", rotationStrength), 0.0f, 100.0f);
	impulseX = std::clamp(GetFloat(a_ini, a_section, "fImpulseX", impulseX), -100.0f, 100.0f);
	impulseY = std::clamp(GetFloat(a_ini, a_section, "fImpulseY", impulseY), -100.0f, 100.0f);
	impulseZ = std::clamp(GetFloat(a_ini, a_section, "fImpulseZ", impulseZ), -100.0f, 100.0f);
	rotImpulseX = std::clamp(GetFloat(a_ini, a_section, "fRotImpulseX", rotImpulseX), -100.0f, 100.0f);
	rotImpulseY = std::clamp(GetFloat(a_ini, a_section, "fRotImpulseY", rotImpulseY), -100.0f, 100.0f);
	rotImpulseZ = std::clamp(GetFloat(a_ini, a_section, "fRotImpulseZ", rotImpulseZ), -100.0f, 100.0f);
}

ActionSettings ActionSettings::Blend(const ActionSettings& a_lhs, const ActionSettings& a_rhs, float a_t)
{
	a_t = std::clamp(a_t, 0.0f, 1.0f);
	const float inv = 1.0f - a_t;

	ActionSettings result;
	result.enabled = a_t < 0.5f ? a_lhs.enabled : a_rhs.enabled;
	result.multiplier = a_lhs.multiplier * inv + a_rhs.multiplier * a_t;
	result.blendTime = a_lhs.blendTime * inv + a_rhs.blendTime * a_t;
	result.stiffness = a_lhs.stiffness * inv + a_rhs.stiffness * a_t;
	result.damping = a_lhs.damping * inv + a_rhs.damping * a_t;
	result.positionStrength = a_lhs.positionStrength * inv + a_rhs.positionStrength * a_t;
	result.rotationStrength = a_lhs.rotationStrength * inv + a_rhs.rotationStrength * a_t;
	result.impulseX = a_lhs.impulseX * inv + a_rhs.impulseX * a_t;
	result.impulseY = a_lhs.impulseY * inv + a_rhs.impulseY * a_t;
	result.impulseZ = a_lhs.impulseZ * inv + a_rhs.impulseZ * a_t;
	result.rotImpulseX = a_lhs.rotImpulseX * inv + a_rhs.rotImpulseX * a_t;
	result.rotImpulseY = a_lhs.rotImpulseY * inv + a_rhs.rotImpulseY * a_t;
	result.rotImpulseZ = a_lhs.rotImpulseZ * inv + a_rhs.rotImpulseZ * a_t;
	return result;
}

void ADSDampeningSettings::Load(CSimpleIniA& a_ini)
{
	constexpr auto section = "ADSDampening";
	enabled = a_ini.GetBoolValue(section, "bEnabled", enabled);
	blendTime = std::clamp(GetFloat(a_ini, section, "fBlendTime", blendTime), 0.0f, 2.0f);
	idleScale = std::clamp(GetFloat(a_ini, section, "fIdleScale", idleScale), 0.0f, 1.0f);
	movementScale = std::clamp(GetFloat(a_ini, section, "fMovementScale", movementScale), 0.0f, 1.0f);
	sneakScale = std::clamp(GetFloat(a_ini, section, "fSneakScale", sneakScale), 0.0f, 1.0f);
	jumpScale = std::clamp(GetFloat(a_ini, section, "fJumpScale", jumpScale), 0.0f, 1.0f);
	fireScale = std::clamp(GetFloat(a_ini, section, "fFireScale", fireScale), 0.0f, 1.0f);
	hitScale = std::clamp(GetFloat(a_ini, section, "fHitScale", hitScale), 0.0f, 1.0f);
	scopedExtraScale = std::clamp(GetFloat(a_ini, section, "fScopedExtraScale", scopedExtraScale), 0.0f, 1.0f);
}

void VignetteSettings::Load(CSimpleIniA& a_ini)
{
	constexpr auto section = "Vignette";
	enabled = a_ini.GetBoolValue(section, "bEnabled", enabled);
	sneakEnabled = a_ini.GetBoolValue(section, "bSneakEnabled", sneakEnabled);
	adsEnabled = a_ini.GetBoolValue(section, "bADSEnabled", adsEnabled);
	sneakIntensity = std::clamp(GetFloat(a_ini, section, "fSneakIntensity", sneakIntensity), 0.0f, kMaxIntensity);
	adsIntensity = std::clamp(GetFloat(a_ini, section, "fADSIntensity", adsIntensity), 0.0f, kMaxIntensity);
	blendInTime = std::clamp(GetFloat(a_ini, section, "fBlendInTime", blendInTime), 0.01f, 5.0f);
	blendOutTime = std::clamp(GetFloat(a_ini, section, "fBlendOutTime", blendOutTime), 0.01f, 5.0f);
}

void CrouchSlideShakeSettings::Load(CSimpleIniA& a_ini)
{
	constexpr auto section = "CrouchSlideShake";
	enabled = a_ini.GetBoolValue(section, "bEnabled", enabled);
	intensity = std::clamp(GetFloat(a_ini, section, "fIntensity", intensity), 0.0f, 3.0f);
	frequency = std::clamp(GetFloat(a_ini, section, "fFrequency", frequency), 1.0f, 30.0f);
	posAmplitude = std::clamp(GetFloat(a_ini, section, "fPosAmplitude", posAmplitude), 0.0f, 0.5f);
	rotAmplitude = std::clamp(GetFloat(a_ini, section, "fRotAmplitude", rotAmplitude), 0.0f, 3.0f);
	blendInTime = std::clamp(GetFloat(a_ini, section, "fBlendInTime", blendInTime), 0.01f, 2.0f);
	blendOutTime = std::clamp(GetFloat(a_ini, section, "fBlendOutTime", blendOutTime), 0.01f, 2.0f);
}

void LandingShakeSettings::Load(CSimpleIniA& a_ini)
{
	constexpr auto section = "LandingShake";
	enabled = a_ini.GetBoolValue(section, "bEnabled", enabled);

	scaleMode = std::clamp(static_cast<int>(a_ini.GetLongValue(section, "iScaleMode", scaleMode)), 0, 2);
	minHeight = std::clamp(GetFloat(a_ini, section, "fMinHeight", minHeight), 0.0f, 2000.0f);
	maxHeight = std::clamp(GetFloat(a_ini, section, "fMaxHeight", maxHeight), 1.0f, 5000.0f);
	minAirTime = std::clamp(GetFloat(a_ini, section, "fMinAirTime", minAirTime), 0.0f, 5.0f);
	maxAirTime = std::clamp(GetFloat(a_ini, section, "fMaxAirTime", maxAirTime), 0.05f, 10.0f);
	// A max at or below the min would make the normalization degenerate.
	maxHeight = std::max(maxHeight, minHeight + 1.0f);
	maxAirTime = std::max(maxAirTime, minAirTime + 0.05f);
	curveExponent = std::clamp(GetFloat(a_ini, section, "fCurveExponent", curveExponent), 0.1f, 5.0f);
	minScale = std::clamp(GetFloat(a_ini, section, "fMinScale", minScale), 0.0f, 3.0f);
	maxScale = std::clamp(GetFloat(a_ini, section, "fMaxScale", maxScale), 0.0f, 5.0f);
	intensity = std::clamp(GetFloat(a_ini, section, "fIntensity", intensity), 0.0f, 5.0f);

	duration = std::clamp(GetFloat(a_ini, section, "fDuration", duration), 0.05f, 3.0f);
	durationHeightBonus = std::clamp(GetFloat(a_ini, section, "fDurationHeightBonus", durationHeightBonus), 0.0f, 3.0f);
	decayCurve = std::clamp(static_cast<int>(a_ini.GetLongValue(section, "iDecayCurve", decayCurve)), 0, 2);
	decayRate = std::clamp(GetFloat(a_ini, section, "fDecayRate", decayRate), 0.5f, 20.0f);

	waveform = std::clamp(static_cast<int>(a_ini.GetLongValue(section, "iWaveform", waveform)), 0, 2);
	frequency = std::clamp(GetFloat(a_ini, section, "fFrequency", frequency), 1.0f, 40.0f);
	frequencyFalloff = std::clamp(GetFloat(a_ini, section, "fFrequencyFalloff", frequencyFalloff), 0.0f, 0.9f);
	posAmpX = std::clamp(GetFloat(a_ini, section, "fPosAmpX", posAmpX), 0.0f, 1.0f);
	posAmpY = std::clamp(GetFloat(a_ini, section, "fPosAmpY", posAmpY), 0.0f, 1.0f);
	posAmpZ = std::clamp(GetFloat(a_ini, section, "fPosAmpZ", posAmpZ), 0.0f, 1.0f);
	rotAmpPitch = std::clamp(GetFloat(a_ini, section, "fRotAmpPitch", rotAmpPitch), 0.0f, 10.0f);
	rotAmpRoll = std::clamp(GetFloat(a_ini, section, "fRotAmpRoll", rotAmpRoll), 0.0f, 10.0f);
	rotAmpYaw = std::clamp(GetFloat(a_ini, section, "fRotAmpYaw", rotAmpYaw), 0.0f, 10.0f);
	randomization = std::clamp(GetFloat(a_ini, section, "fRandomization", randomization), 0.0f, 1.0f);

	adsScale = std::clamp(GetFloat(a_ini, section, "fADSScale", adsScale), 0.0f, 2.0f);
	scopedScale = std::clamp(GetFloat(a_ini, section, "fScopedScale", scopedScale), 0.0f, 2.0f);
	sneakScale = std::clamp(GetFloat(a_ini, section, "fSneakScale", sneakScale), 0.0f, 2.0f);

	fovPunchEnabled = a_ini.GetBoolValue(section, "bFovPunchEnabled", fovPunchEnabled);
	fovPunchStrength = std::clamp(GetFloat(a_ini, section, "fFovPunchStrength", fovPunchStrength), 0.0f, 25.0f);
	applyToLandImpulse = a_ini.GetBoolValue(section, "bApplyToLandImpulse", applyToLandImpulse);
}

void FireSettings::Load(CSimpleIniA& a_ini)
{
	constexpr auto section = "Fire";
	enabled = a_ini.GetBoolValue(section, "bEnabled", enabled);
	semiMinInterval = std::clamp(GetFloat(a_ini, section, "fSemiMinInterval", semiMinInterval), 0.0f, 1.0f);
	autoLoopInterval = std::clamp(GetFloat(a_ini, section, "fAutoLoopInterval", autoLoopInterval), 0.01f, 0.5f);
	autoRampSeconds = std::clamp(GetFloat(a_ini, section, "fAutoRampSeconds", autoRampSeconds), 0.01f, 5.0f);
	autoMaxMultiplier = std::clamp(GetFloat(a_ini, section, "fAutoMaxMultiplier", autoMaxMultiplier), 0.1f, 5.0f);
	autoStopGraceSeconds = std::clamp(GetFloat(a_ini, section, "fAutoStopGraceSeconds", autoStopGraceSeconds), 0.0f, 1.0f);
	adsMultiplier = std::clamp(GetFloat(a_ini, section, "fADSMultiplier", adsMultiplier), 0.0f, 2.0f);
	scopedMultiplier = std::clamp(GetFloat(a_ini, section, "fScopedMultiplier", scopedMultiplier), 0.0f, 2.0f);
	automaticWeaponMultiplier = std::clamp(GetFloat(a_ini, section, "fAutomaticWeaponMultiplier", automaticWeaponMultiplier), 0.0f, 3.0f);
	pistolMultiplier = std::clamp(GetFloat(a_ini, section, "fPistolMultiplier", pistolMultiplier), 0.0f, 3.0f);
	rifleMultiplier = std::clamp(GetFloat(a_ini, section, "fRifleMultiplier", rifleMultiplier), 0.0f, 3.0f);
	shotgunMultiplier = std::clamp(GetFloat(a_ini, section, "fShotgunMultiplier", shotgunMultiplier), 0.0f, 3.0f);
	heavyMultiplier = std::clamp(GetFloat(a_ini, section, "fHeavyMultiplier", heavyMultiplier), 0.0f, 3.0f);
	energyMultiplier = std::clamp(GetFloat(a_ini, section, "fEnergyMultiplier", energyMultiplier), 0.0f, 3.0f);
}

Settings::Settings()
{
	InitializeDefaults();
}

const char* Settings::GetActionName(ActionType a_type)
{
	const auto idx = static_cast<std::size_t>(a_type);
	return idx < ACTION_NAMES.size() ? ACTION_NAMES[idx] : "Unknown";
}

ActionSettings& Settings::GetActionSettings(ActionType a_type, bool a_weaponDrawn)
{
	const auto idx = static_cast<std::size_t>(a_type);
	return a_weaponDrawn ? drawnActions[idx] : holsteredActions[idx];
}

const ActionSettings& Settings::GetActionSettings(ActionType a_type, bool a_weaponDrawn) const
{
	const auto idx = static_cast<std::size_t>(a_type);
	return a_weaponDrawn ? drawnActions[idx] : holsteredActions[idx];
}

void Settings::InitializeDefaults()
{
	// Defaults baked from the LoreOut tuned INI (v1.1.1).
	auto setAction = [](ActionSettings& s, bool enabled, float mult, float blend, float stiff, float damp,
		float posStr, float rotStr, float ix, float iy, float iz, float rx, float ry, float rz) {
		s.enabled = enabled;
		s.multiplier = mult;
		s.blendTime = blend;
		s.stiffness = stiff;
		s.damping = damp;
		s.positionStrength = posStr;
		s.rotationStrength = rotStr;
		s.impulseX = ix;
		s.impulseY = iy;
		s.impulseZ = iz;
		s.rotImpulseX = rx;
		s.rotImpulseY = ry;
		s.rotImpulseZ = rz;
	};

	setAction(GetActionSettings(ActionType::WalkForward, true),
		true, 0.4f, 0.25f, 100.0f, 7.9f,
		5.0f, 3.0f,
		0.0f, 0.0f, 0.0f,
		0.0f, 0.0f, 0.0f);
	setAction(GetActionSettings(ActionType::WalkForward, false),
		true, 0.4f, 0.25f, 100.0f, 9.3f,
		5.0f, 3.0f,
		0.0f, 0.0f, 0.0f,
		0.0f, 0.0f, 0.0f);

	setAction(GetActionSettings(ActionType::WalkBackward, true),
		true, 0.7f, 0.1f, 80.0f, 6.0f,
		2.0f, 1.5f,
		0.0f, -2.0f, 0.5f,
		-0.5f, 0.0f, 0.0f);
	setAction(GetActionSettings(ActionType::WalkBackward, false),
		true, 0.7f, 0.1f, 80.0f, 6.0f,
		2.0f, 1.5f,
		0.0f, -2.0f, 0.5f,
		-0.5f, 0.0f, 0.0f);

	setAction(GetActionSettings(ActionType::WalkLeft, true),
		true, 1.0f, 0.1f, 80.0f, 6.0f,
		2.0f, 1.5f,
		0.0f, 0.0f, 0.0f,
		0.0f, 0.4f, 0.0f);
	setAction(GetActionSettings(ActionType::WalkLeft, false),
		true, 1.0f, 0.1f, 80.0f, 6.0f,
		2.0f, 1.5f,
		0.0f, 0.0f, 0.0f,
		0.0f, 0.7f, 0.0f);

	setAction(GetActionSettings(ActionType::WalkRight, true),
		true, 1.0f, 0.1f, 80.0f, 6.0f,
		2.0f, 1.5f,
		0.0f, 0.0f, 0.0f,
		0.0f, -0.4f, 0.0f);
	setAction(GetActionSettings(ActionType::WalkRight, false),
		true, 1.0f, 0.1f, 80.0f, 6.0f,
		2.0f, 1.5f,
		0.0f, 0.0f, 0.0f,
		0.0f, -0.4f, 0.0f);

	setAction(GetActionSettings(ActionType::RunForward, true),
		true, 0.8f, 0.25f, 121.0f, 8.0f,
		4.0f, 2.5f,
		0.0f, 3.0f, 1.0f,
		1.0f, 0.0f, 0.0f);
	setAction(GetActionSettings(ActionType::RunForward, false),
		true, 0.8f, 0.25f, 121.0f, 11.0f,
		4.0f, 2.5f,
		0.0f, 3.0f, 1.0f,
		1.0f, 0.0f, 0.0f);

	setAction(GetActionSettings(ActionType::RunBackward, true),
		true, 0.6f, 0.1f, 100.0f, 6.5f,
		4.0f, 2.5f,
		0.0f, -3.0f, 1.0f,
		-1.0f, 0.0f, 0.0f);
	setAction(GetActionSettings(ActionType::RunBackward, false),
		true, 0.6f, 0.1f, 100.0f, 6.5f,
		4.0f, 2.5f,
		0.0f, -3.0f, 1.0f,
		-1.0f, 0.0f, 0.0f);

	setAction(GetActionSettings(ActionType::RunLeft, true),
		true, 1.0f, 0.15f, 100.0f, 11.5f,
		4.0f, 2.5f,
		0.0f, 0.0f, 0.0f,
		0.0f, 1.0f, 0.0f);
	setAction(GetActionSettings(ActionType::RunLeft, false),
		true, 1.0f, 0.15f, 100.0f, 11.5f,
		4.0f, 2.5f,
		0.0f, 0.0f, 0.0f,
		0.0f, 1.0f, 0.0f);

	setAction(GetActionSettings(ActionType::RunRight, true),
		true, 0.5f, 0.15f, 111.0f, 11.5f,
		4.0f, 2.5f,
		0.0f, 0.0f, 1.0f,
		0.0f, -1.0f, 0.0f);
	setAction(GetActionSettings(ActionType::RunRight, false),
		true, 0.5f, 0.15f, 111.0f, 11.5f,
		4.0f, 2.5f,
		0.0f, 0.0f, 1.0f,
		0.0f, -1.0f, 0.0f);

	setAction(GetActionSettings(ActionType::SprintForward, true),
		true, 0.8f, 0.15f, 190.0f, 1.4f,
		8.0f, 4.8f,
		0.0f, -0.2f, 0.0f,
		0.1f, -0.2f, 0.1f);
	setAction(GetActionSettings(ActionType::SprintForward, false),
		true, 0.8f, 0.15f, 190.0f, 1.4f,
		8.0f, 4.8f,
		0.0f, -0.2f, 0.0f,
		0.1f, -0.2f, 0.1f);

	setAction(GetActionSettings(ActionType::SneakWalkForward, true),
		true, 0.4f, 0.25f, 100.0f, 9.3f,
		5.0f, 3.0f,
		0.0f, 0.0f, 0.0f,
		0.0f, 0.0f, 0.0f);
	setAction(GetActionSettings(ActionType::SneakWalkForward, false),
		true, 0.4f, 0.25f, 100.0f, 9.3f,
		5.0f, 3.0f,
		0.0f, 0.0f, 0.0f,
		0.0f, 0.0f, 0.0f);

	setAction(GetActionSettings(ActionType::SneakWalkBackward, true),
		true, 0.7f, 0.1f, 80.0f, 6.0f,
		2.0f, 1.5f,
		0.0f, -2.0f, 0.5f,
		-0.5f, 0.0f, 0.0f);
	setAction(GetActionSettings(ActionType::SneakWalkBackward, false),
		true, 0.7f, 0.1f, 80.0f, 6.0f,
		2.0f, 1.5f,
		0.0f, -2.0f, 0.5f,
		-0.5f, 0.0f, 0.0f);

	setAction(GetActionSettings(ActionType::SneakWalkLeft, true),
		true, 1.0f, 0.1f, 80.0f, 6.0f,
		2.0f, 1.5f,
		0.0f, 0.0f, 0.0f,
		0.0f, 0.4f, 0.0f);
	setAction(GetActionSettings(ActionType::SneakWalkLeft, false),
		true, 1.0f, 0.1f, 80.0f, 6.0f,
		2.0f, 1.5f,
		0.0f, 0.0f, 0.0f,
		0.0f, 0.4f, 0.0f);

	setAction(GetActionSettings(ActionType::SneakWalkRight, true),
		true, 1.0f, 0.1f, 80.0f, 6.0f,
		2.0f, 1.5f,
		0.0f, 0.0f, 0.0f,
		0.0f, -0.4f, 0.0f);
	setAction(GetActionSettings(ActionType::SneakWalkRight, false),
		true, 1.0f, 0.1f, 80.0f, 6.0f,
		2.0f, 1.5f,
		0.0f, 0.0f, 0.0f,
		0.0f, -0.4f, 0.0f);

	setAction(GetActionSettings(ActionType::SneakRunForward, true),
		true, 0.4f, 0.2f, 121.0f, 10.0f,
		4.0f, 2.5f,
		0.0f, 0.0f, 0.0f,
		0.1f, 0.0f, 0.0f);
	setAction(GetActionSettings(ActionType::SneakRunForward, false),
		true, 0.4f, 0.2f, 121.0f, 10.0f,
		4.0f, 2.5f,
		0.0f, 0.0f, 0.0f,
		0.1f, 0.0f, 0.0f);

	setAction(GetActionSettings(ActionType::SneakRunBackward, true),
		true, 0.6f, 0.15f, 100.0f, 6.5f,
		4.0f, 2.5f,
		0.0f, 0.0f, 0.0f,
		-0.1f, 0.0f, 0.0f);
	setAction(GetActionSettings(ActionType::SneakRunBackward, false),
		true, 0.6f, 0.15f, 100.0f, 6.5f,
		4.0f, 2.5f,
		0.0f, 0.0f, 0.0f,
		-0.1f, 0.0f, 0.0f);

	setAction(GetActionSettings(ActionType::SneakRunLeft, true),
		true, 0.6f, 0.2f, 100.0f, 11.5f,
		4.0f, 2.5f,
		0.0f, 0.0f, 0.0f,
		0.0f, 0.4f, 0.0f);
	setAction(GetActionSettings(ActionType::SneakRunLeft, false),
		true, 0.6f, 0.2f, 100.0f, 11.5f,
		4.0f, 2.5f,
		0.0f, 0.0f, 0.0f,
		0.0f, -0.4f, 0.0f);

	setAction(GetActionSettings(ActionType::SneakRunRight, true),
		true, 0.6f, 0.2f, 111.0f, 11.5f,
		4.0f, 2.5f,
		0.0f, 0.0f, 0.0f,
		0.0f, -0.4f, 0.0f);
	setAction(GetActionSettings(ActionType::SneakRunRight, false),
		true, 0.6f, 0.2f, 111.0f, 11.5f,
		4.0f, 2.5f,
		0.0f, 0.0f, 0.0f,
		0.0f, -0.4f, 0.0f);

	setAction(GetActionSettings(ActionType::Jump, true),
		true, 0.3f, 0.05f, 61.0f, 4.6f,
		6.0f, 3.0f,
		0.0f, 4.0f, -2.2f,
		-2.0f, -0.2f, 0.1f);
	setAction(GetActionSettings(ActionType::Jump, false),
		true, 0.3f, 0.05f, 61.0f, 4.6f,
		6.0f, 3.0f,
		0.0f, 4.0f, -2.2f,
		-2.0f, -0.2f, 0.1f);

	setAction(GetActionSettings(ActionType::Land, true),
		true, 0.5f, 0.1f, 220.0f, 5.2f,
		7.3f, 9.0f,
		0.2f, 0.2f, 0.1f,
		0.1f, -0.5f, -0.3f);
	setAction(GetActionSettings(ActionType::Land, false),
		true, 0.5f, 0.07f, 299.0f, 4.9f,
		7.3f, 9.0f,
		0.4f, 0.2f, -2.4f,
		-0.8f, -0.1f, 0.2f);

	setAction(GetActionSettings(ActionType::Sneak, true),
		true, 1.0f, 0.05f, 110.0f, 5.7f,
		4.0f, 3.6f,
		0.0f, 0.2f, -0.8f,
		1.1f, -0.7f, 0.2f);
	setAction(GetActionSettings(ActionType::Sneak, false),
		true, 1.0f, 0.05f, 110.0f, 5.7f,
		4.0f, 3.6f,
		0.0f, 0.2f, -0.8f,
		1.1f, -0.7f, 0.2f);

	setAction(GetActionSettings(ActionType::UnSneak, true),
		true, 0.8f, 0.1f, 170.0f, 10.6f,
		5.4f, 4.1f,
		0.0f, -1.0f, 0.4f,
		-1.0f, 0.4f, -0.1f);
	setAction(GetActionSettings(ActionType::UnSneak, false),
		true, 0.8f, 0.1f, 170.0f, 10.6f,
		5.4f, 4.1f,
		0.0f, -1.0f, 0.4f,
		-1.0f, 0.4f, -0.1f);

	setAction(GetActionSettings(ActionType::TakingHit, true),
		true, 1.0f, 0.0f, 370.0f, 9.4f,
		12.0f, 8.0f,
		0.0f, -0.6f, 0.0f,
		0.8f, 0.3f, -0.4f);
	setAction(GetActionSettings(ActionType::TakingHit, false),
		true, 1.0f, 0.0f, 370.0f, 9.4f,
		12.0f, 8.0f,
		0.0f, -0.6f, 0.0f,
		0.8f, 0.3f, -0.4f);

	setAction(GetActionSettings(ActionType::Headshot, true),
		true, 1.0f, 0.02f, 139.0f, 5.9f,
		8.0f, 6.0f,
		0.0f, 1.0f, -1.0f,
		11.0f, 1.9f, -2.2f);
	setAction(GetActionSettings(ActionType::Headshot, false),
		true, 1.0f, 0.02f, 75.0f, 5.9f,
		8.0f, 6.0f,
		0.0f, 1.0f, -1.0f,
		11.0f, 1.9f, -2.2f);

	setAction(GetActionSettings(ActionType::Hitting, true),
		false, 0.3f, 0.1f, 235.0f, 3.2f,
		7.2f, 9.2f,
		0.4f, 0.2f, -1.5f,
		0.4f, 0.1f, -0.2f);
	setAction(GetActionSettings(ActionType::Hitting, false),
		false, 0.2f, 0.1f, 180.0f, 14.0f,
		6.0f, 4.0f,
		0.0f, -4.0f, 2.0f,
		-2.0f, 0.0f, 0.0f);

	setAction(GetActionSettings(ActionType::FireSemi, true),
		true, 0.4f, 0.1f, 310.0f, 7.8f,
		6.6f, 6.1f,
		0.0f, 1.5f, 0.0f,
		0.4f, 0.4f, -0.1f);
	setAction(GetActionSettings(ActionType::FireSemi, false),
		true, 1.0f, 0.0f, 150.0f, 10.0f,
		5.0f, 4.0f,
		0.0f, -3.0f, 2.0f,
		-3.0f, 0.0f, 0.0f);

	setAction(GetActionSettings(ActionType::FireAutoStart, true),
		true, 0.85f, 0.025f, 170.0f, 15.0f,
		6.0f, 4.0f,
		0.0f, -2.0f, 0.6f,
		-1.4f, 0.0f, 0.2f);
	setAction(GetActionSettings(ActionType::FireAutoStart, false),
		true, 0.425f, 0.025f, 170.0f, 15.0f,
		6.0f, 4.0f,
		0.0f, -2.0f, 0.6f,
		-1.4f, 0.0f, 0.2f);

	setAction(GetActionSettings(ActionType::FireAutoLoop, true),
		true, 0.55f, 0.01f, 180.0f, 16.0f,
		5.5f, 3.5f,
		0.0f, -1.2f, 0.35f,
		-0.75f, 0.0f, 0.15f);
	setAction(GetActionSettings(ActionType::FireAutoLoop, false),
		true, 0.275f, 0.01f, 180.0f, 16.0f,
		5.5f, 3.5f,
		0.0f, -1.2f, 0.35f,
		-0.75f, 0.0f, 0.15f);

	setAction(GetActionSettings(ActionType::FireAutoStop, true),
		true, 0.35f, 0.05f, 130.0f, 14.0f,
		4.5f, 3.0f,
		0.0f, 1.0f, -0.2f,
		0.9f, 0.0f, 0.0f);
	setAction(GetActionSettings(ActionType::FireAutoStop, false),
		true, 0.175f, 0.05f, 130.0f, 14.0f,
		4.5f, 3.0f,
		0.0f, 1.0f, -0.2f,
		0.9f, 0.0f, 0.0f);

	setAction(GetActionSettings(ActionType::ADSEnter, true),
		true, 1.0f, 0.09f, 160.0f, 7.0f,
		2.0f, 3.5f,
		0.0f, 0.0f, 0.0f,
		0.25f, -0.17f, 0.1f);
	setAction(GetActionSettings(ActionType::ADSEnter, false),
		false, 1.0f, 0.05f, 120.0f, 10.0f,
		2.0f, 1.5f,
		0.0f, 1.2f, 0.4f,
		-0.8f, 0.0f, 0.0f);

	setAction(GetActionSettings(ActionType::ADSExit, true),
		true, 1.0f, 0.05f, 155.0f, 5.3f,
		2.0f, 1.5f,
		0.0f, 0.0f, 0.0f,
		-0.5f, 0.0f, 0.0f);
	setAction(GetActionSettings(ActionType::ADSExit, false),
		false, 1.0f, 0.05f, 100.0f, 9.0f,
		2.0f, 1.5f,
		0.0f, -1.0f, -0.3f,
		0.6f, 0.0f, 0.0f);

	// ADS transition envelopes (peak offsets stay zero; enabled to match LoreOut).
	adsEnterCurve.enabled = true;
	adsEnterCurve.curveType = 1;
	adsExitCurve.enabled = true;
	adsExitCurve.curveType = 0;
}

void Settings::LoadActionSet(CSimpleIniA& a_ini, bool a_drawn)
{
	for (std::size_t i = 0; i < ACTION_NAMES.size(); ++i) {
		const std::string suffix = a_drawn ? "_Drawn" : "_Holstered";
		std::string section = std::string(ACTION_NAMES[i]) + suffix;
		GetActionSettings(static_cast<ActionType>(i), a_drawn).Load(a_ini, section.c_str());

	}

	const std::string fireSemiSection = a_drawn ? "FireSemi_Drawn" : "FireSemi_Holstered";
	GetActionSettings(ActionType::FireSemi, a_drawn).Load(a_ini, fireSemiSection.c_str());
}

void Settings::Load()
{
	InitializeDefaults();

	CSimpleIniA ini;
	ini.SetUnicode();
	const wchar_t* path = IniExists(INI_PATH) ? INI_PATH : LOCAL_INI_PATH;
	if (ini.LoadFile(path) < 0) {
		logger::warn("[FPCameraOverhaul] Could not load INI at Data/F4SE/Plugins/FPCameraOverhaul.ini or local fallback");
		return;
	}

	enabled = ini.GetBoolValue("General", "bEnabled", enabled);
	globalIntensity = std::clamp(GetFloat(ini, "General", "fGlobalIntensity", globalIntensity), 0.0f, 10.0f);
	smoothingFactor = std::clamp(GetFloat(ini, "General", "fSmoothingFactor", smoothingFactor), 0.0f, 1.0f);
	resetOnPause = ini.GetBoolValue("General", "bResetOnPause", resetOnPause);
	springSubsteps = std::clamp(static_cast<int>(ini.GetLongValue("General", "iSpringSubsteps", springSubsteps)), 1, 8);

	speedBasedBlending = ini.GetBoolValue("Movement", "bSpeedBasedBlending", speedBasedBlending);
	walkToRunGracePeriod = std::clamp(GetFloat(ini, "Movement", "fWalkToRunGracePeriod", walkToRunGracePeriod), 0.0f, 1.0f);

	scaleJumpByAirTime = ini.GetBoolValue("Jump", "bScaleByAirTime", scaleJumpByAirTime);
	jumpMinAirTime = std::clamp(GetFloat(ini, "Jump", "fMinAirTime", jumpMinAirTime), 0.0f, 2.0f);
	jumpMaxAirTimeScale = std::clamp(GetFloat(ini, "Jump", "fMaxAirTimeScale", jumpMaxAirTimeScale), 0.1f, 10.0f);
	landBaseScale = std::clamp(GetFloat(ini, "Jump", "fLandBaseScale", landBaseScale), 0.0f, 5.0f);
	landAirTimeScale = std::clamp(GetFloat(ini, "Jump", "fLandAirTimeScale", landAirTimeScale), 0.0f, 5.0f);

	weaponDrawnEnabled = ini.GetBoolValue("WeaponState", "bWeaponDrawnEnabled", weaponDrawnEnabled);
	weaponHolsteredEnabled = ini.GetBoolValue("WeaponState", "bWeaponHolsteredEnabled", weaponHolsteredEnabled);
	weaponDrawnMult = std::clamp(GetFloat(ini, "WeaponState", "fWeaponDrawnMult", weaponDrawnMult), 0.0f, 10.0f);
	weaponHolsteredMult = std::clamp(GetFloat(ini, "WeaponState", "fWeaponHolsteredMult", weaponHolsteredMult), 0.0f, 10.0f);

	settleDelay = std::clamp(GetFloat(ini, "Settling", "fSettleDelay", settleDelay), 0.0f, 5.0f);
	settleSpeed = std::clamp(GetFloat(ini, "Settling", "fSettleSpeed", settleSpeed), 0.0f, 20.0f);
	settleDampingMult = std::clamp(GetFloat(ini, "Settling", "fSettleDampingMult", settleDampingMult), 1.0f, 10.0f);

	idleNoiseEnabledDrawn = ini.GetBoolValue("IdleNoise_Drawn", "bEnabled", idleNoiseEnabledDrawn);
	idleNoisePosAmpXDrawn = GetFloat(ini, "IdleNoise_Drawn", "fPosAmpX", idleNoisePosAmpXDrawn);
	idleNoisePosAmpYDrawn = GetFloat(ini, "IdleNoise_Drawn", "fPosAmpY", idleNoisePosAmpYDrawn);
	idleNoisePosAmpZDrawn = GetFloat(ini, "IdleNoise_Drawn", "fPosAmpZ", idleNoisePosAmpZDrawn);
	idleNoiseRotAmpXDrawn = GetFloat(ini, "IdleNoise_Drawn", "fRotAmpX", idleNoiseRotAmpXDrawn);
	idleNoiseRotAmpYDrawn = GetFloat(ini, "IdleNoise_Drawn", "fRotAmpY", idleNoiseRotAmpYDrawn);
	idleNoiseRotAmpZDrawn = GetFloat(ini, "IdleNoise_Drawn", "fRotAmpZ", idleNoiseRotAmpZDrawn);
	idleNoiseFrequencyDrawn = GetFloat(ini, "IdleNoise_Drawn", "fFrequency", idleNoiseFrequencyDrawn);

	const char* holsteredIdleSection = "IdleNoise_Holstered";
	idleNoiseEnabledHolstered = ini.GetBoolValue(holsteredIdleSection, "bEnabled", idleNoiseEnabledHolstered);
	idleNoisePosAmpXHolstered = GetFloat(ini, holsteredIdleSection, "fPosAmpX", idleNoisePosAmpXHolstered);
	idleNoisePosAmpYHolstered = GetFloat(ini, holsteredIdleSection, "fPosAmpY", idleNoisePosAmpYHolstered);
	idleNoisePosAmpZHolstered = GetFloat(ini, holsteredIdleSection, "fPosAmpZ", idleNoisePosAmpZHolstered);
	idleNoiseRotAmpXHolstered = GetFloat(ini, holsteredIdleSection, "fRotAmpX", idleNoiseRotAmpXHolstered);
	idleNoiseRotAmpYHolstered = GetFloat(ini, holsteredIdleSection, "fRotAmpY", idleNoiseRotAmpYHolstered);
	idleNoiseRotAmpZHolstered = GetFloat(ini, holsteredIdleSection, "fRotAmpZ", idleNoiseRotAmpZHolstered);
	idleNoiseFrequencyHolstered = GetFloat(ini, holsteredIdleSection, "fFrequency", idleNoiseFrequencyHolstered);
	idleNoiseBlendTime = std::clamp(GetFloat(ini, "IdleNoise", "fBlendTime", idleNoiseBlendTime), 0.01f, 10.0f);
	dialogueDisableIdleNoise = ini.GetBoolValue("IdleNoise", "bDialogueDisableIdleNoise", dialogueDisableIdleNoise);

	// Sprint FOV disabled
	// sprintFovEnabled = ini.GetBoolValue("SprintEffects", "bFovEnabled", sprintFovEnabled);
	// sprintFovDelta = std::clamp(GetFloat(ini, "SprintEffects", "fFovDelta", sprintFovDelta), -40.0f, 40.0f);
	// sprintFovBlendSpeed = std::clamp(GetFloat(ini, "SprintEffects", "fFovBlendSpeed", sprintFovBlendSpeed), 0.1f, 20.0f);

	fovPunchHitEnabled = ini.GetBoolValue("FOVPunch", "bHitEnabled", fovPunchHitEnabled);
	fovPunchFireEnabled = ini.GetBoolValue("FOVPunch", "bFireEnabled", ini.GetBoolValue("FOVPunch", "bArrowEnabled", fovPunchFireEnabled));
	fovPunchHitStrength = std::clamp(GetFloat(ini, "FOVPunch", "fHitStrength", fovPunchHitStrength), 0.0f, 25.0f);
	fovPunchFireStrength = std::clamp(GetFloat(ini, "FOVPunch", "fFireStrength", GetFloat(ini, "FOVPunch", "fArrowStrength", fovPunchFireStrength)), 0.0f, 25.0f);
	fovPunchDuration = std::clamp(GetFloat(ini, "FOVPunch", "fDuration", fovPunchDuration), 0.05f, 2.0f);

	hitRandomization = std::clamp(GetFloat(ini, "HitSettings", "fRandomization", hitRandomization), 0.0f, 1.0f);

	adsTransitionDampenEnabled = ini.GetBoolValue("ADSTransition", "bDampenOnTransition", adsTransitionDampenEnabled);
	adsTransitionDampenFactor = std::clamp(GetFloat(ini, "ADSTransition", "fDampenFactor", adsTransitionDampenFactor), 0.0f, 1.0f);

	auto loadCurve = [&](ADSTransitionCurveSettings& c, const char* section) {
		c.enabled      = ini.GetBoolValue(section, "bEnabled", c.enabled);
		c.curveType    = std::clamp(static_cast<int>(ini.GetLongValue(section, "iCurveType", c.curveType)), 0, 3);
		c.peakOffsetX  = GetFloat(ini, section, "fPeakOffsetX",  c.peakOffsetX);
		c.peakOffsetY  = GetFloat(ini, section, "fPeakOffsetY",  c.peakOffsetY);
		c.peakOffsetZ  = GetFloat(ini, section, "fPeakOffsetZ",  c.peakOffsetZ);
		c.peakRotPitch = GetFloat(ini, section, "fPeakRotPitch", c.peakRotPitch);
		c.peakRotYaw   = GetFloat(ini, section, "fPeakRotYaw",   c.peakRotYaw);
		c.peakRotRoll  = GetFloat(ini, section, "fPeakRotRoll",  c.peakRotRoll);
		c.peakPosition = std::clamp(GetFloat(ini, section, "fPeakPosition", c.peakPosition), 0.0f, 1.0f);
		c.asymmetry    = std::clamp(GetFloat(ini, section, "fAsymmetry",    c.asymmetry),    -1.0f, 1.0f);
		c.duration     = std::clamp(GetFloat(ini, section, "fDuration",     c.duration),      0.0f, 5.0f);
	};
	loadCurve(adsEnterCurve, "ADSEnterCurve");
	loadCurve(adsExitCurve,  "ADSExitCurve");

	debugLogging = ini.GetBoolValue("Debug", "bDebugLogging", debugLogging);
	debugOnScreen = ini.GetBoolValue("Debug", "bDebugOnScreen", debugOnScreen);
	enableHotReload = ini.GetBoolValue("Debug", "bEnableHotReload", enableHotReload);
	hotReloadIntervalSec = std::clamp(GetFloat(ini, "Debug", "fHotReloadInterval", hotReloadIntervalSec), 0.25f, 60.0f);

	fire.Load(ini);
	adsDampening.Load(ini);
	vignette.Load(ini);
	crouchSlideShake.Load(ini);
	landingShake.Load(ini);
	LoadActionSet(ini, true);
	LoadActionSet(ini, false);

	std::error_code ec;
	lastWriteTime = std::filesystem::last_write_time(path, ec);
	++settingsVersion;
	logger::info("[FPCameraOverhaul] Settings loaded from {}", std::filesystem::path(path).string());
}

void Settings::Save()
{
	CSimpleIniA ini;
	ini.SetUnicode();

	ini.SetBoolValue("General", "bEnabled", enabled);
	ini.SetDoubleValue("General", "fGlobalIntensity", globalIntensity);
	ini.SetDoubleValue("General", "fSmoothingFactor", smoothingFactor);
	ini.SetBoolValue("General", "bResetOnPause", resetOnPause);
	ini.SetLongValue("General", "iSpringSubsteps", springSubsteps);

	ini.SetBoolValue("Movement", "bSpeedBasedBlending", speedBasedBlending);
	ini.SetDoubleValue("Movement", "fWalkToRunGracePeriod", walkToRunGracePeriod);

	ini.SetBoolValue("Jump", "bScaleByAirTime", scaleJumpByAirTime);
	ini.SetDoubleValue("Jump", "fMinAirTime", jumpMinAirTime);
	ini.SetDoubleValue("Jump", "fMaxAirTimeScale", jumpMaxAirTimeScale);
	ini.SetDoubleValue("Jump", "fLandBaseScale", landBaseScale);
	ini.SetDoubleValue("Jump", "fLandAirTimeScale", landAirTimeScale);

	ini.SetBoolValue("WeaponState", "bWeaponDrawnEnabled", weaponDrawnEnabled);
	ini.SetBoolValue("WeaponState", "bWeaponHolsteredEnabled", weaponHolsteredEnabled);
	ini.SetDoubleValue("WeaponState", "fWeaponDrawnMult", weaponDrawnMult);
	ini.SetDoubleValue("WeaponState", "fWeaponHolsteredMult", weaponHolsteredMult);

	ini.SetDoubleValue("Settling", "fSettleDelay", settleDelay);
	ini.SetDoubleValue("Settling", "fSettleSpeed", settleSpeed);
	ini.SetDoubleValue("Settling", "fSettleDampingMult", settleDampingMult);

	ini.SetBoolValue("IdleNoise_Drawn", "bEnabled", idleNoiseEnabledDrawn);
	ini.SetDoubleValue("IdleNoise_Drawn", "fPosAmpX", idleNoisePosAmpXDrawn);
	ini.SetDoubleValue("IdleNoise_Drawn", "fPosAmpY", idleNoisePosAmpYDrawn);
	ini.SetDoubleValue("IdleNoise_Drawn", "fPosAmpZ", idleNoisePosAmpZDrawn);
	ini.SetDoubleValue("IdleNoise_Drawn", "fRotAmpX", idleNoiseRotAmpXDrawn);
	ini.SetDoubleValue("IdleNoise_Drawn", "fRotAmpY", idleNoiseRotAmpYDrawn);
	ini.SetDoubleValue("IdleNoise_Drawn", "fRotAmpZ", idleNoiseRotAmpZDrawn);
	ini.SetDoubleValue("IdleNoise_Drawn", "fFrequency", idleNoiseFrequencyDrawn);

	ini.SetBoolValue("IdleNoise_Holstered", "bEnabled", idleNoiseEnabledHolstered);
	ini.SetDoubleValue("IdleNoise_Holstered", "fPosAmpX", idleNoisePosAmpXHolstered);
	ini.SetDoubleValue("IdleNoise_Holstered", "fPosAmpY", idleNoisePosAmpYHolstered);
	ini.SetDoubleValue("IdleNoise_Holstered", "fPosAmpZ", idleNoisePosAmpZHolstered);
	ini.SetDoubleValue("IdleNoise_Holstered", "fRotAmpX", idleNoiseRotAmpXHolstered);
	ini.SetDoubleValue("IdleNoise_Holstered", "fRotAmpY", idleNoiseRotAmpYHolstered);
	ini.SetDoubleValue("IdleNoise_Holstered", "fRotAmpZ", idleNoiseRotAmpZHolstered);
	ini.SetDoubleValue("IdleNoise_Holstered", "fFrequency", idleNoiseFrequencyHolstered);
	ini.SetDoubleValue("IdleNoise", "fBlendTime", idleNoiseBlendTime);
	ini.SetBoolValue("IdleNoise", "bDialogueDisableIdleNoise", dialogueDisableIdleNoise);

	// Sprint FOV disabled
	// ini.SetBoolValue("SprintEffects", "bFovEnabled", sprintFovEnabled);
	// ini.SetDoubleValue("SprintEffects", "fFovDelta", sprintFovDelta);
	// ini.SetDoubleValue("SprintEffects", "fFovBlendSpeed", sprintFovBlendSpeed);

	ini.SetBoolValue("FOVPunch", "bHitEnabled", fovPunchHitEnabled);
	ini.SetBoolValue("FOVPunch", "bFireEnabled", fovPunchFireEnabled);
	ini.SetDoubleValue("FOVPunch", "fHitStrength", fovPunchHitStrength);
	ini.SetDoubleValue("FOVPunch", "fFireStrength", fovPunchFireStrength);
	ini.SetDoubleValue("FOVPunch", "fDuration", fovPunchDuration);

	ini.SetDoubleValue("HitSettings", "fRandomization", hitRandomization);

	ini.SetBoolValue("ADSTransition", "bDampenOnTransition", adsTransitionDampenEnabled);
	ini.SetDoubleValue("ADSTransition", "fDampenFactor", adsTransitionDampenFactor);

	auto saveCurve = [&](const ADSTransitionCurveSettings& c, const char* section) {
		ini.SetBoolValue(section,   "bEnabled",      c.enabled);
		ini.SetLongValue(section,   "iCurveType",    c.curveType);
		ini.SetDoubleValue(section, "fPeakOffsetX",  c.peakOffsetX);
		ini.SetDoubleValue(section, "fPeakOffsetY",  c.peakOffsetY);
		ini.SetDoubleValue(section, "fPeakOffsetZ",  c.peakOffsetZ);
		ini.SetDoubleValue(section, "fPeakRotPitch", c.peakRotPitch);
		ini.SetDoubleValue(section, "fPeakRotYaw",   c.peakRotYaw);
		ini.SetDoubleValue(section, "fPeakRotRoll",  c.peakRotRoll);
		ini.SetDoubleValue(section, "fPeakPosition", c.peakPosition);
		ini.SetDoubleValue(section, "fAsymmetry",    c.asymmetry);
		ini.SetDoubleValue(section, "fDuration",     c.duration);
	};
	saveCurve(adsEnterCurve, "ADSEnterCurve");
	saveCurve(adsExitCurve,  "ADSExitCurve");

	ini.SetBoolValue("Debug", "bDebugLogging", debugLogging);
	ini.SetBoolValue("Debug", "bDebugOnScreen", debugOnScreen);
	ini.SetBoolValue("Debug", "bEnableHotReload", enableHotReload);
	ini.SetDoubleValue("Debug", "fHotReloadInterval", hotReloadIntervalSec);

	ini.SetBoolValue("Fire", "bEnabled", fire.enabled);
	ini.SetDoubleValue("Fire", "fSemiMinInterval", fire.semiMinInterval);
	ini.SetDoubleValue("Fire", "fAutoLoopInterval", fire.autoLoopInterval);
	ini.SetDoubleValue("Fire", "fAutoRampSeconds", fire.autoRampSeconds);
	ini.SetDoubleValue("Fire", "fAutoMaxMultiplier", fire.autoMaxMultiplier);
	ini.SetDoubleValue("Fire", "fAutoStopGraceSeconds", fire.autoStopGraceSeconds);
	ini.SetDoubleValue("Fire", "fADSMultiplier", fire.adsMultiplier);
	ini.SetDoubleValue("Fire", "fScopedMultiplier", fire.scopedMultiplier);
	ini.SetDoubleValue("Fire", "fAutomaticWeaponMultiplier", fire.automaticWeaponMultiplier);
	ini.SetDoubleValue("Fire", "fPistolMultiplier", fire.pistolMultiplier);
	ini.SetDoubleValue("Fire", "fRifleMultiplier", fire.rifleMultiplier);
	ini.SetDoubleValue("Fire", "fShotgunMultiplier", fire.shotgunMultiplier);
	ini.SetDoubleValue("Fire", "fHeavyMultiplier", fire.heavyMultiplier);
	ini.SetDoubleValue("Fire", "fEnergyMultiplier", fire.energyMultiplier);

	ini.SetBoolValue("ADSDampening", "bEnabled", adsDampening.enabled);
	ini.SetDoubleValue("ADSDampening", "fBlendTime", adsDampening.blendTime);
	ini.SetDoubleValue("ADSDampening", "fIdleScale", adsDampening.idleScale);
	ini.SetDoubleValue("ADSDampening", "fMovementScale", adsDampening.movementScale);
	ini.SetDoubleValue("ADSDampening", "fSneakScale", adsDampening.sneakScale);
	ini.SetDoubleValue("ADSDampening", "fJumpScale", adsDampening.jumpScale);
	ini.SetDoubleValue("ADSDampening", "fFireScale", adsDampening.fireScale);
	ini.SetDoubleValue("ADSDampening", "fHitScale", adsDampening.hitScale);
	ini.SetDoubleValue("ADSDampening", "fScopedExtraScale", adsDampening.scopedExtraScale);

	ini.SetBoolValue("Vignette", "bEnabled", vignette.enabled);
	ini.SetBoolValue("Vignette", "bSneakEnabled", vignette.sneakEnabled);
	ini.SetBoolValue("Vignette", "bADSEnabled", vignette.adsEnabled);
	ini.SetDoubleValue("Vignette", "fSneakIntensity", vignette.sneakIntensity);
	ini.SetDoubleValue("Vignette", "fADSIntensity", vignette.adsIntensity);
	ini.SetDoubleValue("Vignette", "fBlendInTime", vignette.blendInTime);
	ini.SetDoubleValue("Vignette", "fBlendOutTime", vignette.blendOutTime);

	ini.SetBoolValue("CrouchSlideShake", "bEnabled", crouchSlideShake.enabled);
	ini.SetDoubleValue("CrouchSlideShake", "fIntensity", crouchSlideShake.intensity);
	ini.SetDoubleValue("CrouchSlideShake", "fFrequency", crouchSlideShake.frequency);
	ini.SetDoubleValue("CrouchSlideShake", "fPosAmplitude", crouchSlideShake.posAmplitude);
	ini.SetDoubleValue("CrouchSlideShake", "fRotAmplitude", crouchSlideShake.rotAmplitude);
	ini.SetDoubleValue("CrouchSlideShake", "fBlendInTime", crouchSlideShake.blendInTime);
	ini.SetDoubleValue("CrouchSlideShake", "fBlendOutTime", crouchSlideShake.blendOutTime);

	ini.SetBoolValue("LandingShake", "bEnabled", landingShake.enabled);
	ini.SetLongValue("LandingShake", "iScaleMode", landingShake.scaleMode);
	ini.SetDoubleValue("LandingShake", "fMinHeight", landingShake.minHeight);
	ini.SetDoubleValue("LandingShake", "fMaxHeight", landingShake.maxHeight);
	ini.SetDoubleValue("LandingShake", "fMinAirTime", landingShake.minAirTime);
	ini.SetDoubleValue("LandingShake", "fMaxAirTime", landingShake.maxAirTime);
	ini.SetDoubleValue("LandingShake", "fCurveExponent", landingShake.curveExponent);
	ini.SetDoubleValue("LandingShake", "fMinScale", landingShake.minScale);
	ini.SetDoubleValue("LandingShake", "fMaxScale", landingShake.maxScale);
	ini.SetDoubleValue("LandingShake", "fIntensity", landingShake.intensity);
	ini.SetDoubleValue("LandingShake", "fDuration", landingShake.duration);
	ini.SetDoubleValue("LandingShake", "fDurationHeightBonus", landingShake.durationHeightBonus);
	ini.SetLongValue("LandingShake", "iDecayCurve", landingShake.decayCurve);
	ini.SetDoubleValue("LandingShake", "fDecayRate", landingShake.decayRate);
	ini.SetLongValue("LandingShake", "iWaveform", landingShake.waveform);
	ini.SetDoubleValue("LandingShake", "fFrequency", landingShake.frequency);
	ini.SetDoubleValue("LandingShake", "fFrequencyFalloff", landingShake.frequencyFalloff);
	ini.SetDoubleValue("LandingShake", "fPosAmpX", landingShake.posAmpX);
	ini.SetDoubleValue("LandingShake", "fPosAmpY", landingShake.posAmpY);
	ini.SetDoubleValue("LandingShake", "fPosAmpZ", landingShake.posAmpZ);
	ini.SetDoubleValue("LandingShake", "fRotAmpPitch", landingShake.rotAmpPitch);
	ini.SetDoubleValue("LandingShake", "fRotAmpRoll", landingShake.rotAmpRoll);
	ini.SetDoubleValue("LandingShake", "fRotAmpYaw", landingShake.rotAmpYaw);
	ini.SetDoubleValue("LandingShake", "fRandomization", landingShake.randomization);
	ini.SetDoubleValue("LandingShake", "fADSScale", landingShake.adsScale);
	ini.SetDoubleValue("LandingShake", "fScopedScale", landingShake.scopedScale);
	ini.SetDoubleValue("LandingShake", "fSneakScale", landingShake.sneakScale);
	ini.SetBoolValue("LandingShake", "bFovPunchEnabled", landingShake.fovPunchEnabled);
	ini.SetDoubleValue("LandingShake", "fFovPunchStrength", landingShake.fovPunchStrength);
	ini.SetBoolValue("LandingShake", "bApplyToLandImpulse", landingShake.applyToLandImpulse);

	for (std::size_t i = 0; i < ACTION_NAMES.size(); ++i) {
		const std::string drawnSection = std::string(ACTION_NAMES[i]) + "_Drawn";
		const std::string holsteredSection = std::string(ACTION_NAMES[i]) + "_Holstered";
		SaveAction(ini, drawnSection.c_str(), drawnActions[i]);
		SaveAction(ini, holsteredSection.c_str(), holsteredActions[i]);
	}

	const wchar_t* path = IniExists(INI_PATH) ? INI_PATH : LOCAL_INI_PATH;
	if (ini.SaveFile(path) < 0) {
		logger::error("[FPCameraOverhaul] Failed to save settings to {}", std::filesystem::path(path).string());
		return;
	}

	std::error_code ec;
	lastWriteTime = std::filesystem::last_write_time(path, ec);
	MarkDirty();
	logger::info("[FPCameraOverhaul] Settings saved to {}", std::filesystem::path(path).string());
}

void Settings::CheckForReload(float a_delta)
{
	if (!enableHotReload) {
		return;
	}

	reloadTimer += a_delta;
	if (reloadTimer < hotReloadIntervalSec) {
		return;
	}
	reloadTimer = 0.0f;

	const wchar_t* path = IniExists(INI_PATH) ? INI_PATH : LOCAL_INI_PATH;
	std::error_code ec;
	const auto writeTime = std::filesystem::last_write_time(path, ec);
	if (!ec && writeTime != lastWriteTime) {
		Load();
	}
}
