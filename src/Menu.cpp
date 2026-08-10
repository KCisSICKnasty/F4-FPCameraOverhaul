#include "Menu.h"
#include "CameraSettle.h"
#include "F4SEMenuFramework.h"
#include "Settings.h"

using namespace ImGuiMCP;

namespace
{
	struct State
	{
		static inline bool initialized{ false };
		static inline bool editMode{ false };
		static inline bool hasUnsavedChanges{ false };
		static inline bool generalExpanded{ true };
		static inline bool weaponStateExpanded{ true };
		static inline bool movementExpanded{ false };
		static inline bool jumpExpanded{ false };
		static inline bool settlingExpanded{ false };
		static inline bool crouchSlideExpanded{ false };
		static inline bool landingShakeExpanded{ false };
		static inline bool idleNoiseExpanded{ false };
		static inline bool fovPunchExpanded{ false };
		static inline bool firearmExpanded{ false };
		static inline bool adsDampeningExpanded{ false };
		static inline bool adsTransitionExpanded{ false };
		static inline bool vignetteExpanded{ false };
		static inline bool debugExpanded{ false };
		static inline bool actionSettingsExpanded{ true };
		static inline int selectedActionIndex{ 0 };
		static inline bool showingDrawnSettings{ true };
	};

	constexpr std::array<const char*, static_cast<std::size_t>(ActionType::kTotal)> ACTION_LABELS{
		"Walk Forward", "Walk Backward", "Walk Left", "Walk Right",
		"Run Forward", "Run Backward", "Run Left", "Run Right",
		"Sprint Forward",
		"Sneak Walk Forward", "Sneak Walk Backward", "Sneak Walk Left", "Sneak Walk Right",
		"Sneak Run Forward", "Sneak Run Backward", "Sneak Run Left", "Sneak Run Right",
		"Jump", "Land", "Sneak", "Un-Sneak",
		"Taking Hit", "Headshot", "Hitting",
		"Fire Semi", "Fire Auto Start", "Fire Auto Loop", "Fire Auto Stop",
		"ADS Enter", "ADS Exit"
	};

	void MarkSettingsChanged()
	{
		State::hasUnsavedChanges = true;
		if (State::editMode) {
			Settings::GetSingleton()->MarkDirty();
		}
	}

	bool SliderFloatWithTooltip(const char* a_label, float* a_value, float a_min, float a_max, const char* a_format, const char* a_tooltip)
	{
		const bool changed = ImGuiMCP::SliderFloat(a_label, a_value, a_min, a_max, a_format);
		if (ImGuiMCP::IsItemHovered() && a_tooltip && a_tooltip[0]) {
			ImGuiMCP::SetTooltip("%s", a_tooltip);
		}
		return changed;
	}

	bool SliderIntWithTooltip(const char* a_label, int* a_value, int a_min, int a_max, const char* a_format, const char* a_tooltip)
	{
		const bool changed = ImGuiMCP::SliderInt(a_label, a_value, a_min, a_max, a_format);
		if (ImGuiMCP::IsItemHovered() && a_tooltip && a_tooltip[0]) {
			ImGuiMCP::SetTooltip("%s", a_tooltip);
		}
		return changed;
	}

	bool CheckboxWithTooltip(const char* a_label, bool* a_value, const char* a_tooltip)
	{
		const bool changed = ImGuiMCP::Checkbox(a_label, a_value);
		if (ImGuiMCP::IsItemHovered() && a_tooltip && a_tooltip[0]) {
			ImGuiMCP::SetTooltip("%s", a_tooltip);
		}
		return changed;
	}

	void DrawHeader()
	{
		auto* settings = Settings::GetSingleton();
		CameraSettle::DebugSnapshot snapshot;
		CameraSettle::CameraSettleManager::GetSingleton()->FillDebugSnapshot(snapshot);

		ImGuiMCP::PushStyleColor(ImGuiCol_Text, State::editMode ? ImVec4(0.2f, 1.0f, 0.2f, 1.0f) : ImVec4(0.7f, 0.7f, 0.7f, 1.0f));
		if (ImGuiMCP::Checkbox("Edit Mode", &State::editMode)) {
			settings->SetEditMode(State::editMode);
		}
		ImGuiMCP::PopStyleColor();
		if (ImGuiMCP::IsItemHovered()) {
			ImGuiMCP::SetTooltip("When enabled, changes apply instantly while playing.\nDisable for better performance when not editing.");
		}

		ImGuiMCP::SameLine();
		ImGuiMCP::Text("|");
		ImGuiMCP::SameLine();
		if (ImGuiMCP::Checkbox("Enabled", &settings->enabled)) {
			MarkSettingsChanged();
		}
		ImGuiMCP::SameLine();
		ImGuiMCP::TextColored(ImVec4(0.5f, 0.5f, 0.5f, 1.0f), "FP Camera Overhaul v1.2.0");

		ImGuiMCP::TextColored(snapshot.inFirstPerson ? ImVec4(0.4f, 1.0f, 0.4f, 1.0f) : ImVec4(0.6f, 0.6f, 0.6f, 1.0f),
			snapshot.inFirstPerson ? "[1st Person]" : "[3rd Person]");
		ImGuiMCP::SameLine();
		ImGuiMCP::TextColored(snapshot.weaponDrawn ? ImVec4(1.0f, 0.8f, 0.3f, 1.0f) : ImVec4(0.6f, 0.6f, 0.6f, 1.0f),
			snapshot.weaponDrawn ? "[Weapon Drawn]" : "[Holstered]");
		ImGuiMCP::SameLine();
		ImGuiMCP::TextColored(snapshot.ads ? ImVec4(0.4f, 0.8f, 1.0f, 1.0f) : ImVec4(0.6f, 0.6f, 0.6f, 1.0f),
			snapshot.ads ? "[ADS]" : "[Hip]");
		if (State::hasUnsavedChanges) {
			ImGuiMCP::SameLine();
			ImGuiMCP::TextColored(ImVec4(1.0f, 0.8f, 0.2f, 1.0f), "(Unsaved changes)");
		}
	}

	void DrawGeneralSettings()
	{
		auto* settings = Settings::GetSingleton();
		if (ImGuiMCP::CollapsingHeader("General Settings", State::generalExpanded ? ImGuiTreeNodeFlags_DefaultOpen : 0)) {
			State::generalExpanded = true;
			if (SliderFloatWithTooltip("Global Intensity", &settings->globalIntensity, 0.0f, 10.0f, "%.2f", "Master multiplier for all camera settle effects")) {
				MarkSettingsChanged();
			}
			if (SliderFloatWithTooltip("Smoothing Factor", &settings->smoothingFactor, 0.0f, 1.0f, "%.2f", "Reserved smoothing control for input/action transitions.")) {
				MarkSettingsChanged();
			}
			if (CheckboxWithTooltip("Disable on Pause", &settings->resetOnPause, "Reset and disable camera offsets while menus pause the game.")) {
				MarkSettingsChanged();
			}
			ImGuiMCP::Separator();
			ImGuiMCP::Text("Performance:");
			if (SliderIntWithTooltip("Spring Substeps", &settings->springSubsteps, 1, 8, "%d", "Number of physics sub-steps per frame.")) {
				settings->springSubsteps = std::clamp(settings->springSubsteps, 1, 8);
				MarkSettingsChanged();
			}
		} else {
			State::generalExpanded = false;
		}
	}

	void DrawWeaponStateSettings()
	{
		auto* settings = Settings::GetSingleton();
		if (ImGuiMCP::CollapsingHeader("Weapon State Settings", State::weaponStateExpanded ? ImGuiTreeNodeFlags_DefaultOpen : 0)) {
			State::weaponStateExpanded = true;
			ImGuiMCP::TextWrapped("Configure different intensities for weapon drawn vs holstered.");
			if (CheckboxWithTooltip("Enable When Drawn", &settings->weaponDrawnEnabled, "Enable effects when weapon is drawn.")) {
				MarkSettingsChanged();
			}
			if (settings->weaponDrawnEnabled &&
				SliderFloatWithTooltip("Drawn Multiplier", &settings->weaponDrawnMult, 0.0f, 10.0f, "%.2f", "Effect intensity multiplier when weapon is drawn.")) {
				MarkSettingsChanged();
			}
			ImGuiMCP::Spacing();
			if (CheckboxWithTooltip("Enable When Holstered", &settings->weaponHolsteredEnabled, "Enable effects when weapon is holstered.")) {
				MarkSettingsChanged();
			}
			if (settings->weaponHolsteredEnabled &&
				SliderFloatWithTooltip("Holstered Multiplier", &settings->weaponHolsteredMult, 0.0f, 10.0f, "%.2f", "Effect intensity multiplier when weapon is holstered.")) {
				MarkSettingsChanged();
			}
		} else {
			State::weaponStateExpanded = false;
		}
	}

	void DrawMovementSettings()
	{
		auto* settings = Settings::GetSingleton();
		if (ImGuiMCP::CollapsingHeader("Movement Settings", State::movementExpanded ? ImGuiTreeNodeFlags_DefaultOpen : 0)) {
			State::movementExpanded = true;
			ImGuiMCP::TextWrapped("Controls walk/run blending and impulse behavior.");
			if (CheckboxWithTooltip("Speed-Based Blending", &settings->speedBasedBlending, "Blend walk/run impulses based on actual movement input magnitude.")) {
				MarkSettingsChanged();
			}
			if (SliderFloatWithTooltip("Walk-to-Run Grace Period", &settings->walkToRunGracePeriod, 0.0f, 0.5f, "%.2f sec", "Skip the walk impulse if movement quickly ramps to run speed.")) {
				MarkSettingsChanged();
			}
		} else {
			State::movementExpanded = false;
		}
	}

	void DrawJumpSettings()
	{
		auto* settings = Settings::GetSingleton();
		if (ImGuiMCP::CollapsingHeader("Jump/Land Settings", State::jumpExpanded ? ImGuiTreeNodeFlags_DefaultOpen : 0)) {
			State::jumpExpanded = true;
			ImGuiMCP::TextWrapped("Controls jump detection and landing impulse scaling.");
			if (CheckboxWithTooltip("Scale by Air Time", &settings->scaleJumpByAirTime, "Scale landing impulse based on how long the player was airborne.")) {
				MarkSettingsChanged();
			}
			if (settings->scaleJumpByAirTime) {
				if (SliderFloatWithTooltip("Min Air Time", &settings->jumpMinAirTime, 0.0f, 0.5f, "%.2f sec", "Minimum air time to trigger landing impulse.")) {
					MarkSettingsChanged();
				}
				if (SliderFloatWithTooltip("Max Air Time Scale", &settings->jumpMaxAirTimeScale, 0.5f, 5.0f, "%.1f sec", "Air time above this is capped for scaling.")) {
					MarkSettingsChanged();
				}
				if (SliderFloatWithTooltip("Base Scale", &settings->landBaseScale, 0.0f, 2.0f, "%.2f", "Base landing impulse scale.")) {
					MarkSettingsChanged();
				}
				if (SliderFloatWithTooltip("Air Time Scale", &settings->landAirTimeScale, 0.0f, 3.0f, "%.2f", "Additional landing scale from air time.")) {
					MarkSettingsChanged();
				}
			}
		} else {
			State::jumpExpanded = false;
		}
	}

	void DrawSettlingSettings()
	{
		auto* settings = Settings::GetSingleton();
		if (ImGuiMCP::CollapsingHeader("Settling Behavior", State::settlingExpanded ? ImGuiTreeNodeFlags_DefaultOpen : 0)) {
			State::settlingExpanded = true;
			ImGuiMCP::TextWrapped("Controls how springs dampen after actions stop.");
			if (SliderFloatWithTooltip("Settle Delay", &settings->settleDelay, 0.0f, 2.0f, "%.2f sec", "Delay before extra settling damping starts.")) {
				MarkSettingsChanged();
			}
			if (SliderFloatWithTooltip("Settle Speed", &settings->settleSpeed, 0.0f, 10.0f, "%.1f", "How quickly extra damping increases.")) {
				MarkSettingsChanged();
			}
			if (SliderFloatWithTooltip("Settle Damping Mult", &settings->settleDampingMult, 1.0f, 10.0f, "%.1fx", "Maximum damping multiplier when settled.")) {
				MarkSettingsChanged();
			}
		} else {
			State::settlingExpanded = false;
		}
	}

	void DrawIdleBlock(const char* a_label, bool* a_enabled, float* a_posX, float* a_posY, float* a_posZ, float* a_rotX, float* a_rotY, float* a_rotZ, float* a_freq)
	{
		if (ImGuiMCP::TreeNode(a_label)) {
			if (CheckboxWithTooltip("Enabled", a_enabled, "Enable idle camera noise for this weapon state.")) {
				MarkSettingsChanged();
			}
			if (*a_enabled) {
				ImGuiMCP::Separator();
				ImGuiMCP::Text("Position Amplitude:");
				if (SliderFloatWithTooltip("X (Left/Right)", a_posX, 0.0f, 0.5f, "%.3f", "Side-to-side position noise.")) MarkSettingsChanged();
				if (SliderFloatWithTooltip("Y (Forward/Back)", a_posY, 0.0f, 0.5f, "%.3f", "Forward/back position noise.")) MarkSettingsChanged();
				if (SliderFloatWithTooltip("Z (Up/Down)", a_posZ, 0.0f, 0.5f, "%.3f", "Breathing/up-down position noise.")) MarkSettingsChanged();
				ImGuiMCP::Separator();
				ImGuiMCP::Text("Rotation Amplitude (degrees):");
				if (SliderFloatWithTooltip("Pitch", a_rotX, 0.0f, 2.0f, "%.2f", "Pitch noise amplitude.")) MarkSettingsChanged();
				if (SliderFloatWithTooltip("Roll", a_rotY, 0.0f, 2.0f, "%.2f", "Roll noise amplitude.")) MarkSettingsChanged();
				if (SliderFloatWithTooltip("Yaw", a_rotZ, 0.0f, 2.0f, "%.2f", "Yaw noise amplitude.")) MarkSettingsChanged();
				ImGuiMCP::Separator();
				if (SliderFloatWithTooltip("Frequency", a_freq, 0.1f, 1.0f, "%.2f", "Noise frequency in cycles per second.")) MarkSettingsChanged();
			}
			ImGuiMCP::TreePop();
		}
	}

	// The crouch-slide shake is an FPGunplayOverhaul integration (that plugin
	// tags the player with "AnimsCrouchSlideKeyword" while sliding), so the
	// section is only shown when FPGunplayOverhaul.dll is actually loaded.
	// All plugin DLLs are loaded long before the menu can be opened, so a
	// one-time module check is reliable here.
	[[nodiscard]] bool IsFPGunplayOverhaulLoaded()
	{
		static const bool loaded = ::GetModuleHandleW(L"FPGunplayOverhaul.dll") != nullptr;
		return loaded;
	}

	void DrawCrouchSlideSettings()
	{
		if (!IsFPGunplayOverhaulLoaded()) {
			return;
		}
		auto* settings = Settings::GetSingleton();
		auto& css = settings->crouchSlideShake;
		if (ImGuiMCP::CollapsingHeader("Crouch Slide", State::crouchSlideExpanded ? ImGuiTreeNodeFlags_DefaultOpen : 0)) {
			State::crouchSlideExpanded = true;
			ImGuiMCP::TextWrapped("Camera shake while crouch-sliding (FPGunplayOverhaul). Blends in when the slide starts and back out when it ends.");
			if (CheckboxWithTooltip("Enable Slide Shake", &css.enabled, "Rumble the camera while the FPGunplayOverhaul crouch slide is active.")) {
				MarkSettingsChanged();
			}
			if (css.enabled) {
				if (SliderFloatWithTooltip("Intensity", &css.intensity, 0.0f, 3.0f, "%.2f",
						"Master strength of the slide shake (scales both position and rotation wobble).")) MarkSettingsChanged();
				if (SliderFloatWithTooltip("Frequency", &css.frequency, 1.0f, 30.0f, "%.1f Hz",
						"Shake speed. Higher = faster judder, lower = slow rumble.")) MarkSettingsChanged();
				if (SliderFloatWithTooltip("Position Amplitude", &css.posAmplitude, 0.0f, 0.5f, "%.3f",
						"Peak positional wobble (lateral and vertical) in camera-bone units.")) MarkSettingsChanged();
				if (SliderFloatWithTooltip("Rotation Amplitude", &css.rotAmplitude, 0.0f, 3.0f, "%.2f deg",
						"Peak rotational wobble in degrees (pitch dominant).")) MarkSettingsChanged();
				if (SliderFloatWithTooltip("Blend In", &css.blendInTime, 0.01f, 2.0f, "%.2f sec",
						"Ramp-up time when the slide starts.")) MarkSettingsChanged();
				if (SliderFloatWithTooltip("Blend Out", &css.blendOutTime, 0.01f, 2.0f, "%.2f sec",
						"Fade-out time when the slide ends.")) MarkSettingsChanged();
			}
		} else {
			State::crouchSlideExpanded = false;
		}
	}

	void DrawLandingShakeSettings()
	{
		auto* settings = Settings::GetSingleton();
		auto& lsk = settings->landingShake;
		if (ImGuiMCP::CollapsingHeader("Landing Shake", State::landingShakeExpanded ? ImGuiTreeNodeFlags_DefaultOpen : 0)) {
			State::landingShakeExpanded = true;
			ImGuiMCP::TextWrapped("Decaying camera shake on touchdown, scaled by how far the player fell. "
								  "Layers on top of the Land impulse (Action Settings > Land), which is unchanged.");
			if (CheckboxWithTooltip("Enable Landing Shake", &lsk.enabled, "Master toggle for the fall-height landing shake.")) {
				MarkSettingsChanged();
			}
			if (!lsk.enabled) {
				ImGuiMCP::PushStyleVar(ImGuiStyleVar_Alpha, 0.5f);
			}

			ImGuiMCP::Separator();
			ImGuiMCP::Text("Scaling by Fall:");
			static const char* kScaleModeNames[] = {
				"Fall Height (drop distance)",
				"Air Time (seconds airborne)",
				"Greater of Both"
			};
			if (ImGuiMCP::BeginCombo("Scale Source", kScaleModeNames[std::clamp(lsk.scaleMode, 0, 2)])) {
				for (int i = 0; i < 3; ++i) {
					const bool sel = (lsk.scaleMode == i);
					if (ImGuiMCP::Selectable(kScaleModeNames[i], sel)) { lsk.scaleMode = i; MarkSettingsChanged(); }
					if (sel) ImGuiMCP::SetItemDefaultFocus();
				}
				ImGuiMCP::EndCombo();
			}
			if (ImGuiMCP::IsItemHovered()) {
				ImGuiMCP::SetTooltip("What drives the shake strength. Fall height is the drop from the highest\n"
									 "point reached while airborne (a jump straight up measures only its apex).");
			}
			if (SliderFloatWithTooltip("Min Fall Height", &lsk.minHeight, 0.0f, 500.0f, "%.0f units",
					"Drops shorter than this produce no shake. ~120 units = player height, ~200 = one storey.")) MarkSettingsChanged();
			if (SliderFloatWithTooltip("Max Fall Height", &lsk.maxHeight, 50.0f, 2000.0f, "%.0f units",
					"Drop at which the shake reaches full strength. Longer falls are capped here.")) MarkSettingsChanged();
			if (SliderFloatWithTooltip("Min Air Time", &lsk.minAirTime, 0.0f, 2.0f, "%.2f sec",
					"Air-time floor, used by the Air Time and Greater scale sources.")) MarkSettingsChanged();
			if (SliderFloatWithTooltip("Max Air Time", &lsk.maxAirTime, 0.1f, 5.0f, "%.2f sec",
					"Air time at which the shake reaches full strength.")) MarkSettingsChanged();
			if (SliderFloatWithTooltip("Curve Exponent", &lsk.curveExponent, 0.1f, 5.0f, "%.2f",
					"Shapes the ramp between min and max. 1 = linear, >1 = only big falls hit hard,\n"
					"<1 = even short drops are noticeable.")) MarkSettingsChanged();
			if (SliderFloatWithTooltip("Strength at Min", &lsk.minScale, 0.0f, 3.0f, "%.2f",
					"Shake scale at the minimum threshold (the smallest landing that shakes at all).")) MarkSettingsChanged();
			if (SliderFloatWithTooltip("Strength at Max", &lsk.maxScale, 0.0f, 5.0f, "%.2f",
					"Shake scale at (and beyond) the maximum threshold.")) MarkSettingsChanged();
			if (SliderFloatWithTooltip("Intensity", &lsk.intensity, 0.0f, 5.0f, "%.2f",
					"Master multiplier over all amplitudes below.")) MarkSettingsChanged();

			ImGuiMCP::Separator();
			ImGuiMCP::Text("Envelope:");
			static const char* kDecayNames[] = { "Exponential (hard hit, trails off)", "Linear (constant fade)", "Smooth (ease-out)" };
			if (ImGuiMCP::BeginCombo("Decay Curve", kDecayNames[std::clamp(lsk.decayCurve, 0, 2)])) {
				for (int i = 0; i < 3; ++i) {
					const bool sel = (lsk.decayCurve == i);
					if (ImGuiMCP::Selectable(kDecayNames[i], sel)) { lsk.decayCurve = i; MarkSettingsChanged(); }
					if (sel) ImGuiMCP::SetItemDefaultFocus();
				}
				ImGuiMCP::EndCombo();
			}
			if (SliderFloatWithTooltip("Duration", &lsk.duration, 0.05f, 3.0f, "%.2f sec",
					"Shake length for a landing at the minimum threshold.")) MarkSettingsChanged();
			if (SliderFloatWithTooltip("Duration Height Bonus", &lsk.durationHeightBonus, 0.0f, 3.0f, "%.2f sec",
					"Extra length added at full fall height, so big falls rattle longer as well as harder.")) MarkSettingsChanged();
			if (lsk.decayCurve == LandingShakeSettings::kExponential &&
				SliderFloatWithTooltip("Decay Rate", &lsk.decayRate, 0.5f, 20.0f, "%.1f",
					"Steepness of the exponential falloff. Higher = snappier, more front-loaded.")) MarkSettingsChanged();

			ImGuiMCP::Separator();
			ImGuiMCP::Text("Oscillation:");
			static const char* kWaveNames[] = { "Sine (clean rumble)", "Rough (sine + noise)", "Noise (chaotic)" };
			if (ImGuiMCP::BeginCombo("Waveform", kWaveNames[std::clamp(lsk.waveform, 0, 2)])) {
				for (int i = 0; i < 3; ++i) {
					const bool sel = (lsk.waveform == i);
					if (ImGuiMCP::Selectable(kWaveNames[i], sel)) { lsk.waveform = i; MarkSettingsChanged(); }
					if (sel) ImGuiMCP::SetItemDefaultFocus();
				}
				ImGuiMCP::EndCombo();
			}
			if (SliderFloatWithTooltip("Frequency", &lsk.frequency, 1.0f, 40.0f, "%.1f Hz",
					"Shake speed. Higher = tighter rattle, lower = heavy lurch.")) MarkSettingsChanged();
			if (SliderFloatWithTooltip("Frequency Falloff", &lsk.frequencyFalloff, 0.0f, 0.9f, "%.2f",
					"Fraction of the speed shed over the shake's life. 0 = constant, 0.5 = ends at half speed.")) MarkSettingsChanged();
			ImGuiMCP::Text("Position Amplitude (bone-local):");
			if (SliderFloatWithTooltip("X (Left/Right)##landShakePos", &lsk.posAmpX, 0.0f, 1.0f, "%.3f", "Peak lateral displacement.")) MarkSettingsChanged();
			if (SliderFloatWithTooltip("Y (Forward/Back)##landShakePos", &lsk.posAmpY, 0.0f, 1.0f, "%.3f", "Peak forward/back displacement.")) MarkSettingsChanged();
			if (SliderFloatWithTooltip("Z (Up/Down)##landShakePos", &lsk.posAmpZ, 0.0f, 1.0f, "%.3f", "Peak vertical displacement — the main impact axis.")) MarkSettingsChanged();
			ImGuiMCP::Text("Rotation Amplitude (degrees):");
			if (SliderFloatWithTooltip("Pitch##landShakeRot", &lsk.rotAmpPitch, 0.0f, 10.0f, "%.2f", "Peak pitch wobble.")) MarkSettingsChanged();
			if (SliderFloatWithTooltip("Roll##landShakeRot", &lsk.rotAmpRoll, 0.0f, 10.0f, "%.2f", "Peak roll wobble.")) MarkSettingsChanged();
			if (SliderFloatWithTooltip("Yaw##landShakeRot", &lsk.rotAmpYaw, 0.0f, 10.0f, "%.2f", "Peak yaw wobble.")) MarkSettingsChanged();
			if (SliderFloatWithTooltip("Randomization", &lsk.randomization, 0.0f, 1.0f, "%.2f",
					"Per-landing scatter of phase and per-axis amplitude. 0 = every landing identical,\n"
					"1 = heavily varied.")) MarkSettingsChanged();

			ImGuiMCP::Separator();
			ImGuiMCP::Text("Context Multipliers:");
			if (SliderFloatWithTooltip("ADS Scale", &lsk.adsScale, 0.0f, 2.0f, "%.2fx", "Shake multiplier while aiming down sights.")) MarkSettingsChanged();
			if (SliderFloatWithTooltip("Scoped Scale", &lsk.scopedScale, 0.0f, 2.0f, "%.2fx", "Extra multiplier on top of ADS Scale while scoped.")) MarkSettingsChanged();
			if (SliderFloatWithTooltip("Sneak Scale", &lsk.sneakScale, 0.0f, 2.0f, "%.2fx", "Shake multiplier while crouched.")) MarkSettingsChanged();

			ImGuiMCP::Separator();
			if (CheckboxWithTooltip("FOV Punch on Landing", &lsk.fovPunchEnabled,
					"Also fire a FOV punch on landing, scaled by the same fall-height factor.")) MarkSettingsChanged();
			if (lsk.fovPunchEnabled &&
				SliderFloatWithTooltip("FOV Punch Strength", &lsk.fovPunchStrength, 0.0f, 25.0f, "%.1f%%",
					"Percent of current FOV to punch at full fall height. Uses the FOV Punch duration.")) MarkSettingsChanged();
			if (CheckboxWithTooltip("Land Impulse Uses Fall Height", &lsk.applyToLandImpulse,
					"Drive the existing Land spring impulse off fall height instead of the\n"
					"Jump/Land section's air-time scaling. Off = stock behaviour.")) MarkSettingsChanged();

			ImGuiMCP::Separator();
			CameraSettle::DebugSnapshot snapshot;
			CameraSettle::CameraSettleManager::GetSingleton()->FillDebugSnapshot(snapshot);
			ImGuiMCP::Text("Last landing: %.0f units, %.2f sec airborne", snapshot.lastFallHeight, snapshot.lastFallAirTime);
			ImGuiMCP::Text("Shake: strength %.2f, envelope %.2f", snapshot.landingShakeStrength, snapshot.landingShakeEnvelope);
			if (ImGuiMCP::Button("Test: Min Height")) {
				CameraSettle::CameraSettleManager::GetSingleton()->TestLandingShake(lsk.minHeight);
			}
			ImGuiMCP::SameLine();
			if (ImGuiMCP::Button("Test: Half")) {
				CameraSettle::CameraSettleManager::GetSingleton()->TestLandingShake((lsk.minHeight + lsk.maxHeight) * 0.5f);
			}
			ImGuiMCP::SameLine();
			if (ImGuiMCP::Button("Test: Max Height")) {
				CameraSettle::CameraSettleManager::GetSingleton()->TestLandingShake(lsk.maxHeight);
			}
			if (ImGuiMCP::IsItemHovered()) {
				ImGuiMCP::SetTooltip("Fire the shake right now at the given fall height, without jumping.\nClose the menu to see it.");
			}

			if (!lsk.enabled) {
				ImGuiMCP::PopStyleVar();
			}
		} else {
			State::landingShakeExpanded = false;
		}
	}

	void DrawIdleNoiseSettings()
	{
		auto* settings = Settings::GetSingleton();
		if (ImGuiMCP::CollapsingHeader("Idle Camera Noise", State::idleNoiseExpanded ? ImGuiTreeNodeFlags_DefaultOpen : 0)) {
			State::idleNoiseExpanded = true;
			ImGuiMCP::TextWrapped("Subtle breathing/sway motion when standing idle. Separate settings for weapon drawn vs holstered.");
			if (SliderFloatWithTooltip("Blend Time", &settings->idleNoiseBlendTime, 0.05f, 3.0f, "%.2f sec", "Blend in/out time for idle noise.")) {
				MarkSettingsChanged();
			}
			if (CheckboxWithTooltip("Disable in Menus", &settings->dialogueDisableIdleNoise, "Blend idle noise out in menus/dialogue-like states.")) {
				MarkSettingsChanged();
			}
			DrawIdleBlock("Weapon Drawn##IdleNoise", &settings->idleNoiseEnabledDrawn,
				&settings->idleNoisePosAmpXDrawn, &settings->idleNoisePosAmpYDrawn, &settings->idleNoisePosAmpZDrawn,
				&settings->idleNoiseRotAmpXDrawn, &settings->idleNoiseRotAmpYDrawn, &settings->idleNoiseRotAmpZDrawn,
				&settings->idleNoiseFrequencyDrawn);
			DrawIdleBlock("Weapon Holstered##IdleNoise", &settings->idleNoiseEnabledHolstered,
				&settings->idleNoisePosAmpXHolstered, &settings->idleNoisePosAmpYHolstered, &settings->idleNoisePosAmpZHolstered,
				&settings->idleNoiseRotAmpXHolstered, &settings->idleNoiseRotAmpYHolstered, &settings->idleNoiseRotAmpZHolstered,
				&settings->idleNoiseFrequencyHolstered);
		} else {
			State::idleNoiseExpanded = false;
		}
	}

	void DrawFovPunchSettings()
	{
		auto* settings = Settings::GetSingleton();
		if (ImGuiMCP::CollapsingHeader("FOV Punch", State::fovPunchExpanded ? ImGuiTreeNodeFlags_DefaultOpen : 0)) {
			State::fovPunchExpanded = true;
			ImGuiMCP::TextWrapped("Quick FOV punch that dips, overshoots, then returns to normal.");
			if (SliderFloatWithTooltip("Punch Duration", &settings->fovPunchDuration, 0.05f, 1.0f, "%.2f sec", "Total time for the full punch.")) MarkSettingsChanged();
			ImGuiMCP::Separator();
			ImGuiMCP::Text("On Taking Hit:");
			if (CheckboxWithTooltip("Enable Hit Punch", &settings->fovPunchHitEnabled, "Apply a FOV punch when hit.")) MarkSettingsChanged();
			if (settings->fovPunchHitEnabled &&
				SliderFloatWithTooltip("Hit Strength", &settings->fovPunchHitStrength, 0.0f, 15.0f, "%.1f%%", "Percent of current FOV to punch.")) MarkSettingsChanged();
			if (SliderFloatWithTooltip("Hit Randomization", &settings->hitRandomization, 0.0f, 1.0f, "%.2f",
					"Randomizes the TakingHit impulse direction each time it fires. "
					"At 0 every hit plays the same configured impulse. At 1.0 each axis "
					"is randomly scattered, producing a chaotic violent-shake feel "
					"(ideal for sustained automatic weapon fire hitting the player).")) MarkSettingsChanged();
			ImGuiMCP::Separator();
			ImGuiMCP::Text("On Fire:");
			if (CheckboxWithTooltip("Enable Fire Punch", &settings->fovPunchFireEnabled, "Apply a FOV punch when firing.")) MarkSettingsChanged();
			if (settings->fovPunchFireEnabled &&
				SliderFloatWithTooltip("Fire Strength", &settings->fovPunchFireStrength, 0.0f, 15.0f, "%.1f%%", "Percent of current FOV to punch.")) MarkSettingsChanged();
		} else {
			State::fovPunchExpanded = false;
		}
	}

	void DrawFirearmSettings()
	{
		auto* settings = Settings::GetSingleton();
		if (ImGuiMCP::CollapsingHeader("Firearm Motion", State::firearmExpanded ? ImGuiTreeNodeFlags_DefaultOpen : 0)) {
			State::firearmExpanded = true;
			ImGuiMCP::TextWrapped("Camera impulses for weapon fire. Automatic fire ramps and loops while the trigger is held.");
			if (CheckboxWithTooltip("Enable Fire Motion", &settings->fire.enabled, "Master toggle for firearm camera impulses.")) MarkSettingsChanged();
			if (SliderFloatWithTooltip("Semi Min Interval", &settings->fire.semiMinInterval, 0.0f, 0.5f, "%.3f sec", "Minimum interval between semi-auto shot impulses.")) MarkSettingsChanged();
			if (SliderFloatWithTooltip("Auto Loop Interval", &settings->fire.autoLoopInterval, 0.01f, 0.25f, "%.3f sec", "Interval between automatic-fire loop impulses.")) MarkSettingsChanged();
			if (SliderFloatWithTooltip("Auto Ramp Seconds", &settings->fire.autoRampSeconds, 0.01f, 3.0f, "%.2f sec", "Time for automatic fire to reach max sustained multiplier.")) MarkSettingsChanged();
			if (SliderFloatWithTooltip("Auto Max Multiplier", &settings->fire.autoMaxMultiplier, 0.1f, 5.0f, "%.2fx", "Maximum sustained automatic-fire multiplier.")) MarkSettingsChanged();
			if (SliderFloatWithTooltip("Auto Stop Grace", &settings->fire.autoStopGraceSeconds, 0.0f, 0.5f, "%.3f sec", "Grace time before auto-stop impulse fires.")) MarkSettingsChanged();
			ImGuiMCP::Separator();
			if (SliderFloatWithTooltip("ADS Multiplier", &settings->fire.adsMultiplier, 0.0f, 2.0f, "%.2fx", "Fire motion multiplier while aiming.")) MarkSettingsChanged();
			if (SliderFloatWithTooltip("Scoped Multiplier", &settings->fire.scopedMultiplier, 0.0f, 2.0f, "%.2fx", "Fire motion multiplier while scoped.")) MarkSettingsChanged();
			if (SliderFloatWithTooltip("Automatic Weapon Mult", &settings->fire.automaticWeaponMultiplier, 0.0f, 3.0f, "%.2fx", "Multiplier for weapons flagged automatic.")) MarkSettingsChanged();
			ImGuiMCP::Separator();
			ImGuiMCP::Text("Weapon Class Multipliers:");
			if (SliderFloatWithTooltip("Pistol", &settings->fire.pistolMultiplier, 0.0f, 3.0f, "%.2fx", "Pistol fire multiplier.")) MarkSettingsChanged();
			if (SliderFloatWithTooltip("Rifle", &settings->fire.rifleMultiplier, 0.0f, 3.0f, "%.2fx", "Rifle fire multiplier.")) MarkSettingsChanged();
			if (SliderFloatWithTooltip("Shotgun", &settings->fire.shotgunMultiplier, 0.0f, 3.0f, "%.2fx", "Shotgun fire multiplier.")) MarkSettingsChanged();
			if (SliderFloatWithTooltip("Heavy", &settings->fire.heavyMultiplier, 0.0f, 3.0f, "%.2fx", "Heavy weapon fire multiplier.")) MarkSettingsChanged();
			if (SliderFloatWithTooltip("Energy", &settings->fire.energyMultiplier, 0.0f, 3.0f, "%.2fx", "Energy weapon fire multiplier.")) MarkSettingsChanged();
		} else {
			State::firearmExpanded = false;
		}
	}

	void DrawADSDampeningSettings()
	{
		auto* settings = Settings::GetSingleton();
		if (ImGuiMCP::CollapsingHeader("ADS Dampening", State::adsDampeningExpanded ? ImGuiTreeNodeFlags_DefaultOpen : 0)) {
			State::adsDampeningExpanded = true;
			ImGuiMCP::TextWrapped(
				"When aiming down sights, scale down each motion category so the camera focuses "
				"on a single point ahead. 0.00 = motion fully suppressed in ADS, 1.00 = no dampening. "
				"Applied to in-flight motion too, so residual oscillations settle the moment you ADS.");

			if (CheckboxWithTooltip("Enable ADS Dampening", &settings->adsDampening.enabled,
					"Master toggle. When off, camera motion is identical hip and ADS.")) {
				MarkSettingsChanged();
			}

			if (!settings->adsDampening.enabled) {
				ImGuiMCP::PushStyleVar(ImGuiStyleVar_Alpha, 0.5f);
			}

			if (SliderFloatWithTooltip("Blend Time", &settings->adsDampening.blendTime, 0.0f, 1.0f, "%.2f sec",
					"How quickly dampening blends in/out when ADS toggles. Lower = snappier focus, higher = smoother transition.")) {
				MarkSettingsChanged();
			}

			ImGuiMCP::Separator();
			ImGuiMCP::Text("Per-Category Scale (1.00 = no dampening, 0.00 = fully suppressed):");

			if (SliderFloatWithTooltip("Idle / Breathing", &settings->adsDampening.idleScale, 0.0f, 1.0f, "%.2f",
					"Ambient breathing & sway sin wave. Set very low for sniper-grade hold.")) MarkSettingsChanged();
			if (SliderFloatWithTooltip("Movement", &settings->adsDampening.movementScale, 0.0f, 1.0f, "%.2f",
					"Walk / run / sprint impulses. Lower = stable while strafing in ADS.")) MarkSettingsChanged();
			if (SliderFloatWithTooltip("Sneak Transitions", &settings->adsDampening.sneakScale, 0.0f, 1.0f, "%.2f",
					"Sneak/un-sneak impulses while in ADS.")) MarkSettingsChanged();
			if (SliderFloatWithTooltip("Jump / Land", &settings->adsDampening.jumpScale, 0.0f, 1.0f, "%.2f",
					"Jump and landing impulses. Lower = smaller view jolt when landing while aiming.")) MarkSettingsChanged();
			if (SliderFloatWithTooltip("Fire (Recoil)", &settings->adsDampening.fireScale, 0.0f, 1.0f, "%.2f",
					"Firearm recoil. Stacks multiplicatively with the Firearm Motion ADS Multiplier above.")) MarkSettingsChanged();
			if (SliderFloatWithTooltip("Hit / Melee", &settings->adsDampening.hitScale, 0.0f, 1.0f, "%.2f",
					"Camera shake from taking hits or melee strikes.")) MarkSettingsChanged();

			ImGuiMCP::Separator();
			if (SliderFloatWithTooltip("Scoped Extra Scale", &settings->adsDampening.scopedExtraScale, 0.0f, 1.0f, "%.2f",
					"Additional multiplier applied on top of all per-category scales when looking through a scope. "
					"e.g. 0.50 cuts everything in half further when scoped.")) MarkSettingsChanged();

			if (!settings->adsDampening.enabled) {
				ImGuiMCP::PopStyleVar();
			}
		} else {
			State::adsDampeningExpanded = false;
		}
	}

	// Draws all settings for one impulse action (enter or exit)
	static void DrawADSImpulseBlock(ActionSettings& s, const char* suffix, const char* enableTip)
	{
		if (CheckboxWithTooltip((std::string("Enable##adsImp") + suffix).c_str(), &s.enabled, enableTip)) MarkSettingsChanged();
		if (!s.enabled) ImGuiMCP::PushStyleVar(ImGuiStyleVar_Alpha, 0.5f);

		ImGuiMCP::Text("Position Impulse:");
		if (SliderFloatWithTooltip((std::string("Lateral (X)##adsImpX") + suffix).c_str(),    &s.impulseX,    -8.0f, 8.0f, "%.2f", "Left/right nudge. Positive = right."))  MarkSettingsChanged();
		if (SliderFloatWithTooltip((std::string("Forward (Y)##adsImpY") + suffix).c_str(),    &s.impulseY,    -8.0f, 8.0f, "%.2f", "Forward/back nudge. Positive = forward.")) MarkSettingsChanged();
		if (SliderFloatWithTooltip((std::string("Vertical (Z)##adsImpZ") + suffix).c_str(),   &s.impulseZ,    -8.0f, 8.0f, "%.2f", "Up/down nudge. Positive = up."))       MarkSettingsChanged();

		ImGuiMCP::Text("Rotation Impulse:");
		if (SliderFloatWithTooltip((std::string("Pitch (RotX)##adsImpRX") + suffix).c_str(),  &s.rotImpulseX, -8.0f, 8.0f, "%.2f", "Pitch. Negative = up, positive = down."))  MarkSettingsChanged();
		if (SliderFloatWithTooltip((std::string("Roll (RotY)##adsImpRY") + suffix).c_str(),   &s.rotImpulseY, -8.0f, 8.0f, "%.2f", "Roll. Positive = tilt right."))         MarkSettingsChanged();
		if (SliderFloatWithTooltip((std::string("Yaw (RotZ)##adsImpRZ") + suffix).c_str(),    &s.rotImpulseZ, -8.0f, 8.0f, "%.2f", "Yaw. Positive = look left."))           MarkSettingsChanged();

		ImGuiMCP::Text("Spring:");
		if (SliderFloatWithTooltip((std::string("Multiplier##adsImpMult") + suffix).c_str(),  &s.multiplier,  0.0f, 3.0f,  "%.2f", "Overall scale for this impulse."))         MarkSettingsChanged();
		if (SliderFloatWithTooltip((std::string("Stiffness##adsImpStiff") + suffix).c_str(),  &s.stiffness,   20.0f, 300.0f, "%.0f", "Higher = snappier return to rest."))      MarkSettingsChanged();
		if (SliderFloatWithTooltip((std::string("Damping##adsImpDamp") + suffix).c_str(),     &s.damping,     1.0f, 30.0f,  "%.1f", "Higher = less oscillation."))              MarkSettingsChanged();
		if (SliderFloatWithTooltip((std::string("Blend Time##adsImpBlend") + suffix).c_str(), &s.blendTime,   0.0f, 0.5f,   "%.3f s", "Ramp time from 0 to full impulse."))   MarkSettingsChanged();
		if (SliderFloatWithTooltip((std::string("Pos Strength##adsImpPS") + suffix).c_str(),  &s.positionStrength, 0.0f, 20.0f, "%.1f", "Scales how far pos impulse displaces the camera.")) MarkSettingsChanged();
		if (SliderFloatWithTooltip((std::string("Rot Strength##adsImpRS") + suffix).c_str(),  &s.rotationStrength, 0.0f, 20.0f, "%.1f", "Scales how far rot impulse rotates the camera."))  MarkSettingsChanged();

		if (!s.enabled) ImGuiMCP::PopStyleVar();
	}

	// Draws the procedural bell-curve transition settings for enter or exit
	static void DrawADSCurveBlock(ADSTransitionCurveSettings& c, const char* suffix, const char* enableTip)
	{
		if (CheckboxWithTooltip((std::string("Enable##adsCurve") + suffix).c_str(), &c.enabled, enableTip)) MarkSettingsChanged();
		if (!c.enabled) ImGuiMCP::PushStyleVar(ImGuiStyleVar_Alpha, 0.5f);

		static const char* kCurveNames[] = { "Sine (smooth bell)", "EaseInOut (cubic bell)", "Bounce (slight overshoot)", "Overshoot (peak + dip)" };
		if (ImGuiMCP::BeginCombo((std::string("Curve Shape##adsCurveType") + suffix).c_str(), kCurveNames[std::clamp(c.curveType, 0, 3)])) {
			for (int i = 0; i < 4; ++i) {
				bool sel = (c.curveType == i);
				if (ImGuiMCP::Selectable(kCurveNames[i], sel)) { c.curveType = i; MarkSettingsChanged(); }
				if (sel) ImGuiMCP::SetItemDefaultFocus();
			}
			ImGuiMCP::EndCombo();
		}

		if (SliderFloatWithTooltip((std::string("Duration##adsCurveDur") + suffix).c_str(), &c.duration, 0.0f, 1.5f, c.duration <= 0.0f ? "auto (weapon data)" : "%.3f s",
				"How long the envelope plays in seconds. 0 = read from weapon's sighted-transition time.")) MarkSettingsChanged();

		if (SliderFloatWithTooltip((std::string("Peak Position##adsCurvePeak") + suffix).c_str(), &c.peakPosition, 0.0f, 1.0f, "%.2f",
				"Where in the [0-1] transition the peak offset occurs. 0.5 = midpoint.")) MarkSettingsChanged();
		if (SliderFloatWithTooltip((std::string("Asymmetry##adsCurveAsym") + suffix).c_str(), &c.asymmetry, -1.0f, 1.0f, "%.2f",
				"Positive = peak earlier (front-loaded), negative = peak later (back-loaded).")) MarkSettingsChanged();

		ImGuiMCP::Text("Peak Additive Position (bone-local):");
		if (SliderFloatWithTooltip((std::string("Lateral (X)##adsCurvePX") + suffix).c_str(),  &c.peakOffsetX, -5.0f, 5.0f, "%.2f", "Lateral displacement at peak.")) MarkSettingsChanged();
		if (SliderFloatWithTooltip((std::string("Forward (Y)##adsCurvePY") + suffix).c_str(),  &c.peakOffsetY, -5.0f, 5.0f, "%.2f", "Forward displacement at peak.")) MarkSettingsChanged();
		if (SliderFloatWithTooltip((std::string("Vertical (Z)##adsCurvePZ") + suffix).c_str(), &c.peakOffsetZ, -5.0f, 5.0f, "%.2f", "Vertical displacement at peak.")) MarkSettingsChanged();

		ImGuiMCP::Text("Peak Additive Rotation (degrees):");
		if (SliderFloatWithTooltip((std::string("Pitch##adsCurveRPitch") + suffix).c_str(), &c.peakRotPitch, -15.0f, 15.0f, "%.2f", "Pitch at peak. Negative = up."))   MarkSettingsChanged();
		if (SliderFloatWithTooltip((std::string("Roll##adsCurveRRoll") + suffix).c_str(),   &c.peakRotRoll,  -15.0f, 15.0f, "%.2f", "Roll at peak. Positive = tilt right.")) MarkSettingsChanged();
		if (SliderFloatWithTooltip((std::string("Yaw##adsCurveRYaw") + suffix).c_str(),     &c.peakRotYaw,   -15.0f, 15.0f, "%.2f", "Yaw at peak. Positive = look left."))  MarkSettingsChanged();

		if (!c.enabled) ImGuiMCP::PopStyleVar();
	}

	void DrawADSTransitionSettings()
	{
		auto* settings = Settings::GetSingleton();
		if (ImGuiMCP::CollapsingHeader("ADS Transition Camera", State::adsTransitionExpanded ? ImGuiTreeNodeFlags_DefaultOpen : 0)) {
			State::adsTransitionExpanded = true;
			ImGuiMCP::TextWrapped(
				"Additive camera motion applied at the moment of raising or lowering sights. "
				"Two independent layers: an instant spring impulse (snappy), and a "
				"procedural bell-curve envelope that tracks the weapon's ADS animation (smooth). "
				"Tune values low — these stack on top of all other motion.");

			// ---- Spring clearing ----
			ImGuiMCP::Separator();
			ImGuiMCP::Text("Motion Clearing on ADS Toggle:");
			if (CheckboxWithTooltip("Clear Residual Motion", &settings->adsTransitionDampenEnabled,
					"Multiply all spring velocities and offsets by the factor below when ADS state "
					"changes, clearing leftover sway before the transition impulse fires.")) MarkSettingsChanged();
			if (settings->adsTransitionDampenEnabled) {
				if (SliderFloatWithTooltip("Clear Factor", &settings->adsTransitionDampenFactor, 0.0f, 1.0f, "%.2f",
						"0 = hard cut all residual motion, 1 = keep all. "
						"0.3 clears 70%% of leftover sway.")) MarkSettingsChanged();
			}

			// ---- ADS Enter ----
			ImGuiMCP::Separator();
			ImGuiMCP::Text("--- ADS ENTER (raising sights) ---");

			ImGuiMCP::Text("Impulse (spring — snappy kick at start):");
			DrawADSImpulseBlock(settings->GetActionSettings(ActionType::ADSEnter, true), "EnterDrawn",
				"Fire a spring impulse the moment the player raises their sights.");

			ImGuiMCP::Spacing();
			ImGuiMCP::Text("Procedural Curve (smooth envelope over ADS anim):");
			DrawADSCurveBlock(settings->adsEnterCurve, "Enter",
				"Play a bell-shaped additive offset timed to the ADS animation. "
				"Independent of the impulse; both can be active simultaneously.");

			// ---- ADS Exit ----
			ImGuiMCP::Separator();
			ImGuiMCP::Text("--- ADS EXIT (lowering sights) ---");

			ImGuiMCP::Text("Impulse (spring — snappy kick at start):");
			DrawADSImpulseBlock(settings->GetActionSettings(ActionType::ADSExit, true), "ExitDrawn",
				"Fire a spring impulse the moment the player lowers their sights.");

			ImGuiMCP::Spacing();
			ImGuiMCP::Text("Procedural Curve (smooth envelope over ADS anim):");
			DrawADSCurveBlock(settings->adsExitCurve, "Exit",
				"Play a bell-shaped additive offset timed to the ADS animation. "
				"Independent of the impulse; both can be active simultaneously.");

		} else {
			State::adsTransitionExpanded = false;
		}
	}

	void DrawVignetteSettings()
	{
		auto* settings = Settings::GetSingleton();
		if (ImGuiMCP::CollapsingHeader("Vignette Effects", State::vignetteExpanded ? ImGuiTreeNodeFlags_DefaultOpen : 0)) {
			State::vignetteExpanded = true;
			ImGuiMCP::TextWrapped(
				"Screen vignette effect that activates when sneaking or aiming down sights. "
				"Rendered as a dithered darkening texture over the screen edges. "
				"Intensity is the opacity from 0 (off) to 1 (full darkening).");

			if (CheckboxWithTooltip("Enable Vignette", &settings->vignette.enabled,
					"Master toggle for the vignette effect system.")) {
				MarkSettingsChanged();
			}

			if (!settings->vignette.enabled) {
				ImGuiMCP::PushStyleVar(ImGuiStyleVar_Alpha, 0.5f);
			}

			ImGuiMCP::Separator();
			ImGuiMCP::Text("Sneak Vignette:");
			if (CheckboxWithTooltip("Enable Sneak Vignette", &settings->vignette.sneakEnabled,
					"Apply the vignette effect while sneaking/crouched.")) {
				MarkSettingsChanged();
			}
			if (settings->vignette.sneakEnabled) {
				if (SliderFloatWithTooltip("Sneak Intensity", &settings->vignette.sneakIntensity, 0.0f, VignetteSettings::kMaxIntensity, "%.2f",
						"Vignette opacity while sneaking (0 = off, 1 = full darkening).")) {
					MarkSettingsChanged();
				}
			}

			ImGuiMCP::Separator();
			ImGuiMCP::Text("ADS Vignette:");
			if (CheckboxWithTooltip("Enable ADS Vignette", &settings->vignette.adsEnabled,
					"Apply the vignette effect while aiming down sights.")) {
				MarkSettingsChanged();
			}
			if (settings->vignette.adsEnabled) {
				if (SliderFloatWithTooltip("ADS Intensity", &settings->vignette.adsIntensity, 0.0f, VignetteSettings::kMaxIntensity, "%.2f",
						"Vignette opacity while aiming down sights (0 = off, 1 = full darkening).")) {
					MarkSettingsChanged();
				}
			}

			ImGuiMCP::Separator();
			ImGuiMCP::Text("Blend Timing:");
			if (SliderFloatWithTooltip("Blend In Time", &settings->vignette.blendInTime, 0.01f, 3.0f, "%.2f sec",
					"How quickly the vignette fades in when entering sneak or ADS.")) {
				MarkSettingsChanged();
			}
			if (SliderFloatWithTooltip("Blend Out Time", &settings->vignette.blendOutTime, 0.01f, 3.0f, "%.2f sec",
					"How quickly the vignette fades out when leaving sneak or ADS.")) {
				MarkSettingsChanged();
			}

			if (!settings->vignette.enabled) {
				ImGuiMCP::PopStyleVar();
			}
		} else {
			State::vignetteExpanded = false;
		}
	}

	void DrawDebugSettings()
	{
		auto* settings = Settings::GetSingleton();
		if (ImGuiMCP::CollapsingHeader("Debug", State::debugExpanded ? ImGuiTreeNodeFlags_DefaultOpen : 0)) {
			State::debugExpanded = true;
			if (CheckboxWithTooltip("Debug Logging", &settings->debugLogging, "Enable detailed debug logging.")) MarkSettingsChanged();
			if (CheckboxWithTooltip("Debug On Screen", &settings->debugOnScreen, "Reserved for on-screen debug notifications where available.")) MarkSettingsChanged();
			if (CheckboxWithTooltip("Enable Hot Reload", &settings->enableHotReload, "Automatically reload INI when it changes.")) MarkSettingsChanged();
			if (SliderFloatWithTooltip("Hot Reload Interval", &settings->hotReloadIntervalSec, 1.0f, 60.0f, "%.0f sec", "How often to check for INI changes.")) MarkSettingsChanged();

			CameraSettle::DebugSnapshot snapshot;
			CameraSettle::CameraSettleManager::GetSingleton()->FillDebugSnapshot(snapshot);
			ImGuiMCP::Separator();
			ImGuiMCP::Text("Live State:");
			ImGuiMCP::Text("Firing: %s  Automatic: %s  Sustained: %.2fs", snapshot.firing ? "yes" : "no", snapshot.automatic ? "yes" : "no", snapshot.sustainedFireSeconds);
			ImGuiMCP::Text("Applied Offset Pos: %.3f %.3f %.3f", snapshot.positionOffset.x, snapshot.positionOffset.y, snapshot.positionOffset.z);
			ImGuiMCP::Text("Applied Offset Rot Rad: %.4f %.4f %.4f", snapshot.rotationOffset.x, snapshot.rotationOffset.y, snapshot.rotationOffset.z);
			ImGuiMCP::Separator();
			ImGuiMCP::Text("FP Camera Node:");
			ImGuiMCP::Text("Base Pos:  %.3f %.3f %.3f", snapshot.cameraNodePositionBefore.x, snapshot.cameraNodePositionBefore.y, snapshot.cameraNodePositionBefore.z);
			ImGuiMCP::Text("Base Rot:  %.3f %.3f %.3f deg", snapshot.cameraNodeRotationBefore.x, snapshot.cameraNodeRotationBefore.y, snapshot.cameraNodeRotationBefore.z);
			ImGuiMCP::Text("Final Pos: %.3f %.3f %.3f", snapshot.cameraNodePositionAfter.x, snapshot.cameraNodePositionAfter.y, snapshot.cameraNodePositionAfter.z);
			ImGuiMCP::Text("Final Rot: %.3f %.3f %.3f deg", snapshot.cameraNodeRotationAfter.x, snapshot.cameraNodeRotationAfter.y, snapshot.cameraNodeRotationAfter.z);
			if (ImGuiMCP::Button("Reset Springs")) {
				CameraSettle::CameraSettleManager::GetSingleton()->Reset();
			}
		} else {
			State::debugExpanded = false;
		}
	}

	void DrawActionEditor(ActionSettings& a_action, const char* a_label, bool a_isDrawn)
	{
		ImGuiMCP::PushID(a_label);
		ImGuiMCP::PushID(a_isDrawn ? "drawn" : "holstered");
		ImGuiMCP::PushStyleColor(ImGuiCol_Text, a_action.enabled ? ImVec4(0.4f, 1.0f, 0.4f, 1.0f) : ImVec4(1.0f, 0.4f, 0.4f, 1.0f));
		if (ImGuiMCP::Checkbox("Enable", &a_action.enabled)) {
			MarkSettingsChanged();
		}
		ImGuiMCP::PopStyleColor();
		ImGuiMCP::SameLine();
		ImGuiMCP::SetNextItemWidth(150.0f);
		if (SliderFloatWithTooltip("Multiplier", &a_action.multiplier, 0.0f, 10.0f, "%.1fx", "Per-action intensity multiplier.")) MarkSettingsChanged();
		ImGuiMCP::SameLine();
		ImGuiMCP::SetNextItemWidth(100.0f);
		if (SliderFloatWithTooltip("Blend", &a_action.blendTime, 0.0f, 1.0f, "%.2fs", "Time to blend impulse into spring.")) MarkSettingsChanged();

		if (!a_action.enabled) {
			ImGuiMCP::PushStyleVar(ImGuiStyleVar_Alpha, 0.5f);
		}
		if (ImGuiMCP::TreeNodeEx("Spring Parameters", ImGuiTreeNodeFlags_DefaultOpen)) {
			if (SliderFloatWithTooltip("Stiffness", &a_action.stiffness, 10.0f, 500.0f, "%.0f", "Higher = faster return to center.")) MarkSettingsChanged();
			if (SliderFloatWithTooltip("Damping", &a_action.damping, 1.0f, 50.0f, "%.1f", "Higher = less oscillation.")) MarkSettingsChanged();
			if (SliderFloatWithTooltip("Position Strength", &a_action.positionStrength, 0.0f, 30.0f, "%.1f", "Position offset strength.")) MarkSettingsChanged();
			if (SliderFloatWithTooltip("Rotation Strength", &a_action.rotationStrength, 0.0f, 20.0f, "%.1f deg", "Rotation offset strength.")) MarkSettingsChanged();
			ImGuiMCP::TreePop();
		}
		if (ImGuiMCP::TreeNodeEx("Position Impulse", ImGuiTreeNodeFlags_DefaultOpen)) {
			ImGuiMCP::TextColored(ImVec4(0.7f, 0.7f, 0.7f, 1.0f), "Direction of initial camera movement");
			if (SliderFloatWithTooltip("X (Left/Right)", &a_action.impulseX, -20.0f, 20.0f, "%.1f", "Horizontal impulse.")) MarkSettingsChanged();
			if (SliderFloatWithTooltip("Y (Forward/Back)", &a_action.impulseY, -20.0f, 20.0f, "%.1f", "Depth impulse.")) MarkSettingsChanged();
			if (SliderFloatWithTooltip("Z (Up/Down)", &a_action.impulseZ, -20.0f, 20.0f, "%.1f", "Vertical impulse.")) MarkSettingsChanged();
			ImGuiMCP::TreePop();
		}
		if (ImGuiMCP::TreeNodeEx("Rotation Impulse", ImGuiTreeNodeFlags_DefaultOpen)) {
			ImGuiMCP::TextColored(ImVec4(0.7f, 0.7f, 0.7f, 1.0f), "Direction of initial camera rotation");
			if (SliderFloatWithTooltip("Pitch (X)", &a_action.rotImpulseX, -15.0f, 15.0f, "%.1f deg", "Pitch impulse.")) MarkSettingsChanged();
			if (SliderFloatWithTooltip("Roll (Y)", &a_action.rotImpulseY, -15.0f, 15.0f, "%.1f deg", "Roll impulse.")) MarkSettingsChanged();
			if (SliderFloatWithTooltip("Yaw (Z)", &a_action.rotImpulseZ, -15.0f, 15.0f, "%.1f deg", "Yaw impulse.")) MarkSettingsChanged();
			ImGuiMCP::TreePop();
		}

		ImGuiMCP::Spacing();
		if (ImGuiMCP::Button("Reset to Defaults")) {
			a_action = ActionSettings{};
			MarkSettingsChanged();
		}
		ImGuiMCP::SameLine();
		if (ImGuiMCP::Button(a_isDrawn ? "Copy to Holstered" : "Copy to Drawn")) {
			auto* settings = Settings::GetSingleton();
			const auto selectedAction = static_cast<ActionType>(State::selectedActionIndex);
			settings->GetActionSettings(selectedAction, !a_isDrawn) = a_action;
			MarkSettingsChanged();
		}

		if (!a_action.enabled) {
			ImGuiMCP::PopStyleVar();
		}
		ImGuiMCP::PopID();
		ImGuiMCP::PopID();
	}

	void DrawActionSettings()
	{
		auto* settings = Settings::GetSingleton();
		if (ImGuiMCP::CollapsingHeader("Per-Action Settings", State::actionSettingsExpanded ? ImGuiTreeNodeFlags_DefaultOpen : 0)) {
			State::actionSettingsExpanded = true;
			ImGuiMCP::TextWrapped("Configure camera settle effects for each action type. Each action has separate weapon drawn and holstered settings.");
			ImGuiMCP::Text("Editing:");
			ImGuiMCP::SameLine();
			if (ImGuiMCP::RadioButton("Weapon Drawn", State::showingDrawnSettings)) {
				State::showingDrawnSettings = true;
			}
			ImGuiMCP::SameLine();
			if (ImGuiMCP::RadioButton("Weapon Holstered", !State::showingDrawnSettings)) {
				State::showingDrawnSettings = false;
			}

			ImGuiMCP::SetNextItemWidth(220.0f);
			if (ImGuiMCP::BeginCombo("Action Type", ACTION_LABELS[State::selectedActionIndex])) {
				for (int i = 0; i < static_cast<int>(ActionType::kTotal); ++i) {
					const bool selected = State::selectedActionIndex == i;
					if (ImGuiMCP::Selectable(ACTION_LABELS[i], selected)) {
						State::selectedActionIndex = i;
					}
					if (selected) {
						ImGuiMCP::SetItemDefaultFocus();
					}
				}
				ImGuiMCP::EndCombo();
			}

			ImGuiMCP::Separator();
			const auto action = static_cast<ActionType>(State::selectedActionIndex);
			DrawActionEditor(settings->GetActionSettings(action, State::showingDrawnSettings), ACTION_LABELS[State::selectedActionIndex], State::showingDrawnSettings);
		} else {
			State::actionSettingsExpanded = false;
		}
	}

	void DrawSaveLoadButtons()
	{
		auto* settings = Settings::GetSingleton();
		if (ImGuiMCP::Button("Save to INI")) {
			settings->Save();
			State::hasUnsavedChanges = false;
		}
		if (ImGuiMCP::IsItemHovered()) {
			ImGuiMCP::SetTooltip("Save all settings to FPCameraOverhaul.ini");
		}
		ImGuiMCP::SameLine();
		if (ImGuiMCP::Button("Reload from INI")) {
			settings->Load();
			State::hasUnsavedChanges = false;
		}
		if (ImGuiMCP::IsItemHovered()) {
			ImGuiMCP::SetTooltip("Reload all settings from FPCameraOverhaul.ini");
		}
		ImGuiMCP::SameLine();
		if (ImGuiMCP::Button("Reset All to INI Defaults")) {
			settings->Load();
			MarkSettingsChanged();
		}

		ImGuiMCP::TextColored(State::hasUnsavedChanges ? ImVec4(1.0f, 0.8f, 0.2f, 1.0f) : ImVec4(0.5f, 0.8f, 0.5f, 1.0f),
			State::hasUnsavedChanges ? "You have unsaved changes. Save to keep them after restart." : "All settings saved.");
		ImGuiMCP::TextColored(ImVec4(0.6f, 0.6f, 0.6f, 1.0f), "Path: Data/F4SE/Plugins/FPCameraOverhaul.ini");
	}

	void __stdcall RenderSettings()
	{
		if (!State::initialized) {
			State::initialized = true;
			State::hasUnsavedChanges = false;
		}

		DrawHeader();
		ImGuiMCP::Separator();

		if (!State::editMode) {
			ImGuiMCP::BeginDisabled();
		}

		DrawGeneralSettings();
		DrawWeaponStateSettings();
		DrawMovementSettings();
		DrawJumpSettings();
		DrawSettlingSettings();
		DrawLandingShakeSettings();
		DrawCrouchSlideSettings();
		DrawIdleNoiseSettings();
		DrawFovPunchSettings();
		DrawFirearmSettings();
		DrawADSDampeningSettings();
		DrawADSTransitionSettings();
		DrawVignetteSettings();
		DrawDebugSettings();
		ImGuiMCP::Separator();
		DrawActionSettings();

		if (!State::editMode) {
			ImGuiMCP::EndDisabled();
			ImGuiMCP::Spacing();
			ImGuiMCP::TextColored(ImVec4(1.0f, 0.8f, 0.3f, 1.0f), "Enable Edit Mode above to modify settings. Changes apply instantly while playing.");
		}

		ImGuiMCP::Separator();
		DrawSaveLoadButtons();
	}

	// ---- Vignette overlay (ImGui HUD layer) --------------------------------
	// The vignette is a single dithered RGBA texture drawn full-screen every
	// frame by F4SE Menu Framework's HUD layer (registered via AddHudElement).
	// The texture's RGB is black and its ALPHA is the falloff shape (transparent
	// centre ramping to opaque edges, with a baked dither to kill 8-bit banding
	// -- the reason we abandoned the Scaleform vector gradient). We tint the draw
	// with white and an alpha equal to the current vignette strength, so the one
	// texture both shapes the vignette and fades with strength. No Scaleform, no
	// SetVariable, no per-layer show/hide: strength in, pixels out.
	//
	// Path is relative to the game's working directory (resolved through the mod
	// manager's virtual file system, exactly like the plugin's INI in
	// Settings.cpp). The texture ships in the mod under Textures\FPCameraOverhaul\.
	constexpr const char* kVignetteTexturePath = "Data/Textures/FPCameraOverhaul/FPCOVignette.png";

	// __stdcall to match F4SEMenuFramework::Model::HudElementCallback.
	void __stdcall RenderVignetteHud()
	{
		const float strength =
			CameraSettle::CameraSettleManager::GetSingleton()->GetVignetteRenderStrength();
		if (strength <= 0.001f) {
			return;  // fully faded out: draw nothing this frame
		}

		// Lazy, cached load. This callback only runs from inside a live ImGui
		// frame (between NewFrame and Render on the D3D present thread), so the
		// framework's D3D device is guaranteed initialised here. Retry a bounded
		// number of times in case the very first frames race texture-loader init;
		// after that, give up quietly (e.g. texture genuinely missing).
		static ImTextureID tex = 0;
		static int loadAttempts = 0;
		if (tex == 0 && loadAttempts < 300) {
			++loadAttempts;
			tex = F4SEMenuFramework::LoadTexture(kVignetteTexturePath);
			if (tex != 0) {
				logger::info("[FPCameraOverhaul][Vignette] Texture loaded: {}", kVignetteTexturePath);
			} else if (loadAttempts == 1) {
				logger::warn("[FPCameraOverhaul][Vignette] Texture load failed (will retry): {}", kVignetteTexturePath);
			}
		}
		if (tex == 0) {
			return;
		}

		auto* io = ImGuiMCP::GetIO();
		if (!io) {
			return;
		}
		const ImVec2 size = io->DisplaySize;
		if (size.x <= 0.0f || size.y <= 0.0f) {
			return;
		}

		auto* drawList = ImGuiMCP::GetBackgroundDrawList();
		if (!drawList) {
			return;
		}

		const int alpha = static_cast<int>(std::lround(std::clamp(strength, 0.0f, 1.0f) * 255.0f));
		if (alpha <= 0) {
			return;
		}
		const ImU32 tint = IM_COL32(255, 255, 255, alpha);
		ImGuiMCP::ImDrawListManager::AddImage(
			drawList, tex,
			ImVec2(0.0f, 0.0f), size,          // p_min, p_max: cover the whole screen
			ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f),  // uv_min, uv_max: full texture
			tint);
	}
}

namespace Menu
{
	void Register()
	{
		if (!F4SEMenuFramework::IsInstalled()) {
			logger::warn("[FPCameraOverhaul] F4SE Menu Framework is not installed - menu and vignette unavailable");
			return;
		}

		F4SEMenuFramework::SetSection("FP Camera Overhaul");
		F4SEMenuFramework::AddSectionItem("Settings", &RenderSettings);

		// Persistent full-screen vignette overlay. Registered here at
		// kGameDataReady, which runs after F4SEMenuFramework.dll is loaded, so
		// IsInstalled() above is reliable (per the framework's registration-order
		// rule). If the framework is absent we returned above and never register
		// the HUD element -- that is exactly the requested behaviour: the vignette
		// is disabled when the menu framework plugin is not present.
		// AddHudElement returns a heap HudElement whose destructor unregisters the
		// callback, so we keep it alive for the whole process lifetime.
		static F4SEMenuFramework::Model::HudElement* s_vignetteHud =
			F4SEMenuFramework::AddHudElement(&RenderVignetteHud);
		(void)s_vignetteHud;

		logger::info("[FPCameraOverhaul] Menu + vignette overlay registered with F4SE Menu Framework");
	}
}
