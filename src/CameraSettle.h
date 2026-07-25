#pragma once

#include "Settings.h"

#include <atomic>
#include <chrono>
#include <mutex>
#include <unordered_map>
#include <string>

namespace RE
{
	struct BSAnimationGraphEvent
	{
		TESObjectREFR* refr;
		BSFixedString animEvent;
		BSFixedString argument;
	};

	namespace BGSAnimationSystemUtils
	{
		inline bool GetEventSourcePointersFromGraph(
			const TESObjectREFR* a_refr,
			BSScrapArray<BSTEventSource<BSAnimationGraphEvent>*>& a_sourcesOut)
		{
			using func_t = decltype(&GetEventSourcePointersFromGraph);
			REL::Relocation<func_t> func{ REL::ID(897074) };
			return func(a_refr, a_sourcesOut);
		}
	}

	// CommonLibF4 only forward-declares TESHitEvent; provide the full layout
	// (PreNG variant, 0x108 bytes). We only need `victim` for player filtering.
	class TESHitEvent
	{
	public:
		char hitData[0xE0];
		TESObjectREFR* victim;              // E0
		TESObjectREFR* attacker;            // E8
		BSFixedString matName;              // F0
		std::uint32_t sourceFormID;         // F8
		std::uint32_t projFormID;           // FC
		bool hasHitData;                    // 100
		char pad101[7];                     // 101
	};
	static_assert(sizeof(TESHitEvent) == 0x108);

	// Free functions matching the engine's internal register/unregister for
	// the global TESHitEvent dispatcher (same IDs as NAF / other F4SE plugins).
	namespace HitEventRegistration
	{
		inline void RegisterForHit(BSTEventSink<TESHitEvent>* a_sink)
		{
			using func_t = decltype(&RegisterForHit);
			REL::Relocation<func_t> func{ REL::ID(1240328) };
			return func(a_sink);
		}

		inline void UnregisterForHit(BSTEventSink<TESHitEvent>* a_sink)
		{
			using func_t = decltype(&UnregisterForHit);
			REL::Relocation<func_t> func{ REL::ID(973940) };
			return func(a_sink);
		}
	}
}

namespace CameraSettle
{
	enum class WeaponClass
	{
		None,
		Pistol,
		Rifle,
		Shotgun,
		Heavy,
		Energy,
		Melee
	};

	struct SpringState
	{
		RE::NiPoint3 positionOffset{ 0.0f, 0.0f, 0.0f };
		RE::NiPoint3 positionVelocity{ 0.0f, 0.0f, 0.0f };
		RE::NiPoint3 rotationOffset{ 0.0f, 0.0f, 0.0f };
		RE::NiPoint3 rotationVelocity{ 0.0f, 0.0f, 0.0f };

		void Reset();
	};

	struct PendingBlend
	{
		bool active{ false };
		float progress{ 0.0f };
		float duration{ 0.1f };
		RE::NiPoint3 posImpulse{ 0.0f, 0.0f, 0.0f };
		RE::NiPoint3 rotImpulse{ 0.0f, 0.0f, 0.0f };

		void Reset();
	};

	class AnimEventSink : public RE::BSTEventSink<RE::BSAnimationGraphEvent>
	{
	public:
		RE::BSEventNotifyControl ProcessEvent(
			const RE::BSAnimationGraphEvent& a_event,
			RE::BSTEventSource<RE::BSAnimationGraphEvent>* a_source) override;

		std::atomic<bool> firedThisFrame{ false };
		std::atomic<bool> meleeThisFrame{ false };
		std::atomic<bool> sneakStartedThisFrame{ false };
		std::atomic<bool> sneakStoppedThisFrame{ false };
		bool registered{ false };

		std::mutex traceMutex;
		std::unordered_map<std::string, std::chrono::steady_clock::time_point> lastTraceLog;
	};

	// Event-based hit detection sink — the C++ equivalent of Papyrus
	// RegisterForHitEvent / OnHit. Fires even in god mode because the
	// engine dispatches TESHitEvent regardless of whether damage is applied.
	class HitEventSink : public RE::BSTEventSink<RE::TESHitEvent>
	{
	public:
		RE::BSEventNotifyControl ProcessEvent(
			const RE::TESHitEvent& a_event,
			RE::BSTEventSource<RE::TESHitEvent>* a_source) override;

		std::atomic<bool> hitThisFrame{ false };
		std::atomic<bool> headshotThisFrame{ false };
		bool registered{ false };

	private:
		static std::uint32_t GetDamageLimb(const char* a_hitData);
		static bool IsHeadLimb(std::uint32_t a_limb);
	};

	struct DebugSnapshot
	{
		bool enabled{ false };
		bool inFirstPerson{ false };
		bool weaponDrawn{ false };
		bool ads{ false };
		bool scoped{ false };
		bool sprinting{ false };
		bool inAir{ false };
		bool firing{ false };
		bool automatic{ false };
		float sustainedFireSeconds{ 0.0f };
		float fovOffset{ 0.0f };
		RE::NiPoint3 positionOffset{};
		RE::NiPoint3 rotationOffset{};
		RE::NiPoint3 cameraNodePositionBefore{};
		RE::NiPoint3 cameraNodeRotationBefore{};
		RE::NiPoint3 cameraNodePositionAfter{};
		RE::NiPoint3 cameraNodeRotationAfter{};
	};

	class CameraSettleManager
	{
	public:
		static CameraSettleManager* GetSingleton()
		{
			static CameraSettleManager singleton;
			return &singleton;
		}

		void Update(float a_delta);
		void ApplyToFPSkeleton();
		void Reset();
		void OnGameLoaded();
		void RegisterAnimEventSink();
		void RegisterHitEventSink();
		void FillDebugSnapshot(DebugSnapshot& a_snapshot) const;

	private:
		CameraSettleManager() = default;

		void DetectActions(RE::PlayerCharacter* a_player, float a_delta);
		ActionType DetectMovementAction(RE::PlayerCharacter* a_player) const;
		void ApplyImpulse(SpringState& a_state, PendingBlend& a_blend, const ActionSettings& a_settings, float a_multiplier, Settings* a_settingsSingleton, ActionType a_actionType = ActionType::kTotal);
		void UpdateBlend(SpringState& a_state, PendingBlend& a_blend, float a_delta);
		void UpdateSpring(SpringState& a_state, const ActionSettings& a_settings, float a_delta, Settings* a_settingsSingleton);
		void ComputePendingOffset(RE::PlayerCamera* a_camera, float a_delta);
		RE::NiNode* FindOrInsertCameraPivot(RE::PlayerCharacter* a_player);
		void StartFovPunch(float a_strengthPercent);
		void UpdateFov(RE::PlayerCamera* a_camera, Settings* a_settings, float a_delta, bool a_sprinting);
		void UpdateVignette(float a_delta, bool a_sneaking, bool a_ads);

		bool IsFirstPerson(RE::PlayerCamera* a_camera) const;
		bool IsVATSCamera(RE::PlayerCamera* a_camera) const;
		bool IsADS(RE::PlayerCamera* a_camera) const;
		bool IsScoped(RE::PlayerCharacter* a_player, RE::PlayerCamera* a_camera) const;
		bool IsInAir(RE::PlayerCharacter* a_player) const;
		bool IsWeaponAutomatic(RE::PlayerCharacter* a_player) const;
		WeaponClass DetectWeaponClass(RE::PlayerCharacter* a_player) const;
		float GetWeaponClassMultiplier(WeaponClass a_class, Settings* a_settings) const;
		RE::TESBoundObject* GetEquippedWeaponBase(RE::PlayerCharacter* a_player) const;
		RE::TBO_InstanceData* GetEquippedWeaponInstanceData(RE::PlayerCharacter* a_player) const;
		bool WeaponHasKeyword(RE::TESBoundObject* a_base, RE::TBO_InstanceData* a_instanceData, const char* a_keyword) const;

		SpringState movementSpring;
		SpringState jumpSpring;
		SpringState sneakSpring;
		SpringState hitSpring;
		SpringState fireSpring;
		SpringState adsSpring;

		PendingBlend movementBlend;
		PendingBlend jumpBlend;
		PendingBlend sneakBlend;
		PendingBlend hitBlend;
		PendingBlend fireBlend;
		PendingBlend adsBlend;

		AnimEventSink animEventSink;
		HitEventSink hitEventSink;

		ActionType currentMovementAction{ ActionType::kTotal };
		ActionType lastMovementAction{ ActionType::kTotal };
		bool isInFirstPerson{ false };
		// True while we are intentionally not running (VATS camera or VATS UI).
		bool vatsSuppressionActive{ false };
		bool wasWeaponDrawn{ false };
		bool wasSprinting{ false };
		bool wasSneaking{ false };
		bool wasInAir{ false };
		bool wasFiring{ false };
		bool wasAutoFiring{ false };
		bool lastWeaponAutomatic{ false };
		bool lastADS{ false };
		bool lastScoped{ false };

		float airTime{ 0.0f };
		float landingCooldown{ 0.0f };
		float fireCooldown{ 0.0f };
		float autoLoopTimer{ 0.0f };
		float sustainedFireTime{ 0.0f };
		float autoStopTimer{ 0.0f };
		float hitCooldown{ 0.0f };
		float idleNoisePhase{ 0.0f };
		float idleNoiseAmplitude{ 0.0f };
		float fovPunchTimer{ 0.0f };
		float fovPunchDuration{ 0.2f };
		float fovPunchStrength{ 0.0f };
		float fovPunchValue{ 0.0f };
		float currentFovOffset{ 0.0f };
		float currentFovPunchOffset{ 0.0f };
		float lastAppliedFovOffset{ 0.0f };
		// Stable base FOV — the value of worldFOV before any of our offsets are
		// applied. Captured once when entering first person and updated whenever
		// the engine makes a legitimate change (e.g. ADS zoom transition).
		float baseFov{ 0.0f };
		// worldFOV as read from the camera after stripping our last offset.
		// Used to detect when the engine legitimately changes the base FOV so we
		// can absorb the new value rather than treating it as our own drift.
		float lastEngineFov{ 0.0f };
		bool baseFovReady{ false };
		float cameraTelemetryLogTimer{ 0.0f };
		float adsDampeningBlend{ 0.0f };
		// Telemetry: throttle for the periodic state-change diagnostic log.
		float stateLogTimer{ 0.0f };
		// Last seen ActorState::stance value (3-bit field). We don't know the
		// exact enum, but transitions in this value are 100% reliable for
		// "the player's posture changed", which is exactly what we need.
		std::uint32_t lastStanceValue{ 0xFFu };
		// Last gunState we logged, to avoid spamming the log every frame.
		std::uint32_t lastLoggedGunState{ 0xFFu };
		// Have we received at least one sneak anim event since plugin load?
		// Used to decide whether to trust anim events or fall back to polling.
		bool sneakAnimEventsSeen{ false };
		// Latch: set when an auto-fire run just ended; cleared when we apply
		// the FireAutoStop impulse (after autoStopTimer expires) or when the
		// player resumes firing. Without this latch we miss the autoStop event
		// because `wasAutoFiring` flips to false the same frame `firing` does.
		bool needsAutoStop{ false };

		// Procedural ADS transition envelope state
		bool adsTransitionActive{ false };
		bool adsTransitionIsEnter{ false };
		float adsTransitionTimer{ 0.0f };
		float adsTransitionDuration{ 0.0f };
		float adsTransitionProgress{ 0.0f };

		bool hasPendingOffset{ false };
		RE::NiPoint3 pendingPosition{ 0.0f, 0.0f, 0.0f };
		RE::NiPoint3 pendingRotation{ 0.0f, 0.0f, 0.0f };
		RE::NiPoint3 debugPosition{ 0.0f, 0.0f, 0.0f };
		RE::NiPoint3 debugRotation{ 0.0f, 0.0f, 0.0f };
		RE::NiPoint3 cameraNodePositionBefore{ 0.0f, 0.0f, 0.0f };
		RE::NiPoint3 cameraNodeRotationBefore{ 0.0f, 0.0f, 0.0f };
		RE::NiPoint3 cameraNodePositionAfter{ 0.0f, 0.0f, 0.0f };
		RE::NiPoint3 cameraNodeRotationAfter{ 0.0f, 0.0f, 0.0f };

		RE::NiNode* cachedTargetNode{ nullptr };
		RE::NiNode* cachedInsertedBone{ nullptr };
		const char* cachedPivotName{ nullptr };
		std::uint32_t cachedFpRootRefId{ 0 };
		bool hasLoggedSkeleton{ false };

		// Vignette (ImGui overlay). The effect is a single dithered RGBA texture
		// drawn full-screen every frame by F4SE Menu Framework's ImGui HUD layer
		// (see Menu.cpp). This class only owns the STRENGTH: it computes the
		// blended 0..1 value on the game's main thread here, then publishes it to
		// vignetteRenderStrength for the render-thread HUD callback to read as the
		// draw alpha. (The old Scaleform overlay-menu path -- LoadMovie, per-layer
		// kShow/kHide, SetVariable "_root._alpha" -- is gone; it banded and could
		// not display a dithered bitmap in a loose SWF.)
		float vignetteCurrentStrength{ 0.0f };
		float vignetteTargetStrength{ 0.0f };
		// Release grace: once ADS/sneak engages the vignette, keep the target
		// engaged for a brief window after the raw signal drops so a 1-2 frame
		// detection dropout cannot collapse the whole overlay (which would read
		// as a flicker/pulse). A genuine, sustained release still closes it once
		// the window elapses.
		float vignetteReleaseGrace{ 0.0f };
		float vignetteHeldTarget{ 0.0f };
		// Rate-limiter for the (debug-only) vignette state probe.
		float vignetteTelemetryTimer{ 0.0f };
		// Published strength (0..1) read by the ImGui HUD callback on the render
		// thread. Atomic because it is written on the main thread (Update) and
		// read on the D3D present/render thread (HUD draw).
		std::atomic<float> vignetteRenderStrength{ 0.0f };

	public:
		// Current vignette draw alpha in [0,1]; read by the ImGui HUD callback.
		float GetVignetteRenderStrength() const
		{
			return vignetteRenderStrength.load(std::memory_order_relaxed);
		}
	};

	void Install();
}
