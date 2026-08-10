#include "CameraSettle.h"

#include <random>

namespace CameraSettle
{
	namespace
	{
		constexpr float PI = 3.14159265358979323846f;
		constexpr float DEG_TO_RAD = PI / 180.0f;
		constexpr float MAX_SUBSTEP = 1.0f / 60.0f;

		thread_local std::mt19937 g_rng{ std::random_device{}() };

		float RandFloat(float a_min, float a_max)
		{
			std::uniform_real_distribution<float> dist(a_min, a_max);
			return dist(g_rng);
		}

		// VATSMenu can be on the stack a frame or two before currentState
		// switches to kVATS; during that window the camera can still read as
		// first-person / iron-sights, which makes our FOV and FP skeleton work
		// fight the engine.
		bool IsVATSMenuOpen()
		{
			auto* ui = RE::UI::GetSingleton();
			return ui && ui->GetMenu("VATSMenu") != nullptr;
		}

		ActionSettings RandomizeHitImpulse(const ActionSettings& a_base, float a_randomization)
		{
			if (a_randomization <= 0.001f) return a_base;

			ActionSettings result = a_base;

			const float posMag = std::sqrt(
				a_base.impulseX * a_base.impulseX +
				a_base.impulseY * a_base.impulseY +
				a_base.impulseZ * a_base.impulseZ);
			const float rotMag = std::sqrt(
				a_base.rotImpulseX * a_base.rotImpulseX +
				a_base.rotImpulseY * a_base.rotImpulseY +
				a_base.rotImpulseZ * a_base.rotImpulseZ);

			auto randAxis = [&](float a_value, float a_magnitude) -> float {
				return a_value + RandFloat(-1.0f, 1.0f) * a_magnitude * a_randomization;
			};

			result.impulseX = randAxis(a_base.impulseX, posMag);
			result.impulseY = randAxis(a_base.impulseY, posMag);
			result.impulseZ = randAxis(a_base.impulseZ, posMag);
			result.rotImpulseX = randAxis(a_base.rotImpulseX, rotMag);
			result.rotImpulseY = randAxis(a_base.rotImpulseY, rotMag);
			result.rotImpulseZ = randAxis(a_base.rotImpulseZ, rotMag);

			return result;
		}

		// ---- Value noise (landing shake) ----------------------------------
		// A cheap deterministic 1-D noise: hash the integer lattice, smoothstep
		// between neighbours. Unlike raw RandFloat this is *continuous*, which
		// is what a shake needs — per-frame white noise would strobe rather than
		// rattle, and would look different at 60 vs 144 fps.
		std::uint32_t Hash32(std::uint32_t a_n)
		{
			a_n ^= a_n >> 16;
			a_n *= 0x7FEB352Du;
			a_n ^= a_n >> 15;
			a_n *= 0x846CA68Bu;
			a_n ^= a_n >> 16;
			return a_n;
		}

		// Noise in [-1, 1]. a_t advances at the shake frequency; a_seed picks a
		// stream so each axis (and each landing) rattles independently.
		float ValueNoise(float a_t, std::uint32_t a_seed)
		{
			const float floored = std::floor(a_t);
			const auto cell = static_cast<std::uint32_t>(static_cast<std::int32_t>(floored));
			const float frac = a_t - floored;

			auto sample = [&](std::uint32_t a_cell) {
				return static_cast<float>(Hash32(a_cell * 374761393u + a_seed) & 0x00FFFFFFu) /
					   static_cast<float>(0x00FFFFFF);
			};

			const float a = sample(cell);
			const float b = sample(cell + 1u);
			const float u = frac * frac * (3.0f - 2.0f * frac);
			return (a + (b - a) * u) * 2.0f - 1.0f;
		}

		// One oscillator sample for the landing shake. Sine is a clean rumble,
		// Noise is fully chaotic, Rough splits the difference (a sine carrier
		// roughened by noise) — that mix reads best for an impact on hard ground.
		float ShakeWave(int a_waveform, float a_phase, float a_noiseT, std::uint32_t a_seed)
		{
			switch (a_waveform) {
			case LandingShakeSettings::kNoise:
				return ValueNoise(a_noiseT, a_seed);
			case LandingShakeSettings::kRough:
				return 0.6f * std::sin(a_phase) + 0.4f * ValueNoise(a_noiseT, a_seed);
			case LandingShakeSettings::kSine:
			default:
				return std::sin(a_phase);
			}
		}

		// NiPoint3 +/-/* are provided by Dear-Modding CommonLibF4; do not
		// redefine free operators here (they become ambiguous with the members).

		RE::NiPoint3 ClampVector(const RE::NiPoint3& a_vec, float a_max)
		{
			return {
				std::clamp(a_vec.x, -a_max, a_max),
				std::clamp(a_vec.y, -a_max, a_max),
				std::clamp(a_vec.z, -a_max, a_max)
			};
		}

		float SmoothStep(float a_t)
		{
			a_t = std::clamp(a_t, 0.0f, 1.0f);
			return a_t * a_t * (3.0f - 2.0f * a_t);
		}

		RE::NiMatrix3 EulerToMatrix(float a_pitch, float a_roll, float a_yaw)
		{
			const float cx = std::cos(a_pitch);
			const float sx = std::sin(a_pitch);
			const float cy = std::cos(a_yaw);
			const float sy = std::sin(a_yaw);
			const float cz = std::cos(a_roll);
			const float sz = std::sin(a_roll);

			RE::NiMatrix3 result;
			result.entry[0][0] = cy * cz;
			result.entry[0][1] = -cy * sz;
			result.entry[0][2] = sy;
			result.entry[0][3] = 0.0f;
			result.entry[1][0] = sx * sy * cz + cx * sz;
			result.entry[1][1] = -sx * sy * sz + cx * cz;
			result.entry[1][2] = -sx * cy;
			result.entry[1][3] = 0.0f;
			result.entry[2][0] = -cx * sy * cz + sx * sz;
			result.entry[2][1] = cx * sy * sz + sx * cz;
			result.entry[2][2] = cx * cy;
			result.entry[2][3] = 0.0f;
			return result;
		}

		RE::NiPoint3 MatrixToEulerDegrees(const RE::NiMatrix3& a_matrix)
		{
			const float yaw = std::asin(std::clamp(a_matrix.entry[0][2], -1.0f, 1.0f));
			const float pitch = std::atan2(-a_matrix.entry[1][2], a_matrix.entry[2][2]);
			const float roll = std::atan2(-a_matrix.entry[0][1], a_matrix.entry[0][0]);
			return {
				pitch / DEG_TO_RAD,
				roll / DEG_TO_RAD,
				yaw / DEG_TO_RAD
			};
		}

		RE::NiMatrix3 Transpose(const RE::NiMatrix3& a_matrix)
		{
			RE::NiMatrix3 result;
			for (int r = 0; r < 3; ++r) {
				for (int c = 0; c < 3; ++c) {
					result.entry[r][c] = a_matrix.entry[c][r];
				}
				result.entry[r][3] = 0.0f;
			}
			return result;
		}

		RE::NiPoint3 MatMulPoint(const RE::NiMatrix3& m, const RE::NiPoint3& p)
		{
			return {
				m.entry[0][0] * p.x + m.entry[0][1] * p.y + m.entry[0][2] * p.z,
				m.entry[1][0] * p.x + m.entry[1][1] * p.y + m.entry[1][2] * p.z,
				m.entry[2][0] * p.x + m.entry[2][1] * p.y + m.entry[2][2] * p.z
			};
		}

		RE::NiMatrix3 Multiply(const RE::NiMatrix3& a_lhs, const RE::NiMatrix3& a_rhs)
		{
			RE::NiMatrix3 result;
			for (int r = 0; r < 3; ++r) {
				for (int c = 0; c < 3; ++c) {
					result.entry[r][c] =
						a_lhs.entry[r][0] * a_rhs.entry[0][c] +
						a_lhs.entry[r][1] * a_rhs.entry[1][c] +
						a_lhs.entry[r][2] * a_rhs.entry[2][c];
				}
				result.entry[r][3] = 0.0f;
			}
			return result;
		}

		bool IsGamePaused()
		{
			auto* ui = RE::UI::GetSingleton();
			return ui && ui->menuMode > 0;
		}

		const char* ActionTypeName(ActionType a_type)
		{
			switch (a_type) {
			case ActionType::WalkForward:       return "WalkForward";
			case ActionType::WalkBackward:      return "WalkBackward";
			case ActionType::WalkLeft:          return "WalkLeft";
			case ActionType::WalkRight:         return "WalkRight";
			case ActionType::RunForward:        return "RunForward";
			case ActionType::RunBackward:       return "RunBackward";
			case ActionType::RunLeft:           return "RunLeft";
			case ActionType::RunRight:          return "RunRight";
			case ActionType::SprintForward:     return "SprintForward";
			case ActionType::SneakWalkForward:  return "SneakWalkForward";
			case ActionType::SneakWalkBackward: return "SneakWalkBackward";
			case ActionType::SneakWalkLeft:     return "SneakWalkLeft";
			case ActionType::SneakWalkRight:    return "SneakWalkRight";
			case ActionType::SneakRunForward:   return "SneakRunForward";
			case ActionType::SneakRunBackward:  return "SneakRunBackward";
			case ActionType::SneakRunLeft:      return "SneakRunLeft";
			case ActionType::SneakRunRight:     return "SneakRunRight";
			case ActionType::Jump:              return "Jump";
			case ActionType::Land:              return "Land";
			case ActionType::Sneak:             return "Sneak";
			case ActionType::UnSneak:           return "UnSneak";
		case ActionType::TakingHit:         return "TakingHit";
		case ActionType::Headshot:          return "Headshot";
		case ActionType::Hitting:           return "Hitting";
			case ActionType::FireSemi:          return "FireSemi";
			case ActionType::FireAutoStart:     return "FireAutoStart";
			case ActionType::FireAutoLoop:      return "FireAutoLoop";
			case ActionType::FireAutoStop:      return "FireAutoStop";
			case ActionType::ADSEnter:          return "ADSEnter";
			case ActionType::ADSExit:           return "ADSExit";
			default:                            return "Unknown";
			}
		}

		// Maps t so that the curve peak lands at peakPos, with optional asymmetry
		// (positive = peak earlier, negative = peak later).
		static float RemapWithAsymmetry(float t, float peakPos, float asym)
		{
			peakPos = std::clamp(peakPos, 0.01f, 0.99f);
			if (t <= peakPos) {
				float newPeak = std::clamp(peakPos * (1.0f - asym * 0.5f), 0.01f, 0.99f);
				return (t / peakPos) * newPeak;
			} else {
				float newPeak = std::clamp(peakPos * (1.0f - asym * 0.5f), 0.01f, 0.99f);
				float rem    = 1.0f - peakPos;
				float remNew = 1.0f - newPeak;
				return (rem > 0.0f) ? newPeak + ((t - peakPos) / rem) * remNew : newPeak;
			}
		}

		// Evaluates a bell-shaped envelope at normalized time t in [0,1].
		// Returns a scalar that peaks near 1.0 and starts/ends near 0.
		static float EvaluateTransitionEnvelope(const ADSTransitionCurveSettings& cfg, float t)
		{
			static constexpr float kPi = 3.14159265358979323846f;
			float tp = RemapWithAsymmetry(t, cfg.peakPosition, cfg.asymmetry);
			switch (cfg.curveType) {
			case 1: {  // EaseInOut — cubic hermite bell
				float half = (tp < 0.5f) ? tp * 2.0f : (1.0f - tp) * 2.0f;
				return half * half * (3.0f - 2.0f * half);
			}
			case 2: {  // Bounce — rises, slight overshoot at peak, returns to 0
				float s      = std::sinf(kPi * tp);
				float bounce = std::sinf(kPi * tp * 2.5f) * 0.15f * (1.0f - tp);
				return std::clamp(s + bounce, -0.3f, 1.3f);
			}
			case 3: {  // Overshoot — peak above 1 then dips below 0
				float s    = std::sinf(kPi * tp);
				float over = std::sinf(kPi * tp * 2.0f) * 0.3f;
				return s + over;
			}
			default:   // 0 = Sine — sin(pi*t) smooth symmetric bell
				return std::sinf(kPi * tp);
			}
		}
	}

	void SpringState::Reset()
	{
		positionOffset = { 0.0f, 0.0f, 0.0f };
		positionVelocity = { 0.0f, 0.0f, 0.0f };
		rotationOffset = { 0.0f, 0.0f, 0.0f };
		rotationVelocity = { 0.0f, 0.0f, 0.0f };
	}

	void PendingBlend::Reset()
	{
		active = false;
		progress = 0.0f;
		duration = 0.1f;
		posImpulse = { 0.0f, 0.0f, 0.0f };
		rotImpulse = { 0.0f, 0.0f, 0.0f };
	}

	RE::BSEventNotifyControl AnimEventSink::ProcessEvent(
		const RE::BSAnimationGraphEvent& a_event,
		RE::BSTEventSource<RE::BSAnimationGraphEvent>*)
	{
		const auto& name = a_event.tag;
		auto* settings = Settings::GetSingleton();
		const bool trace = settings && settings->debugLogging;

		// =====================================================================
		// TRACE: dump every UNIQUE anim event name we observe (rate-limited
		// to once per name per 5 s) when debug logging is on. This is the
		// cheapest way for the user to discover the actual event names their
		// game emits — if the sneak-stop / fire-auto-stop annotations don't
		// match any of the literal names we check below, it'll show up here
		// and we can extend the matchers.
		// =====================================================================
		if (trace && name.c_str() && *name.c_str()) {
			using clock = std::chrono::steady_clock;
			const auto now = clock::now();
			std::string key{ name.c_str() };
			std::lock_guard lock(traceMutex);
			auto it = lastTraceLog.find(key);
			if (it == lastTraceLog.end() ||
				std::chrono::duration_cast<std::chrono::seconds>(now - it->second).count() >= 5) {
				lastTraceLog[key] = now;
				const char* arg = a_event.payload.c_str();
				logger::info("[FPCameraOverhaul][AnimTrace] '{}'{}{}",
					key,
					(arg && *arg) ? " arg=" : "",
					(arg && *arg) ? arg : "");
			}
		}

		// =====================================================================
		// FIRE DETECTION
		// =====================================================================
		// F4 GUN_STATE values (verified by FPInertia & CommonLibF4 PreNG):
		//   0 kDrawn  1 kRelaxed  2 kBlocked  3 kAlert
		//   4 kReloading  5 kThrowing  6 kSighted (ADS hold, NOT firing)
		//   7 kFire        <- hipfire ACTUAL firing
		//   8 kFireSighted <- ADS firing  ACTUAL firing
		//
		// The animation graph emits phantom 'weaponFire' annotations from
		// idle/transition loops (~7-8 Hz at gunState=0/6) so we filter against
		// the live gunState — but we must accept BOTH kFire (7) and kFireSighted
		// (8). The previous code only accepted 8, so hipfire was silently
		// dropped on the floor. That bug is the reason the user reported
		// "fire and fire auto events are not being detected for the impulses."
		// =====================================================================
		if (name == "weaponFire" || name == "WeaponFire") {
			auto* player = RE::PlayerCharacter::GetSingleton();
			const auto gs = player ? static_cast<std::uint32_t>(player->gunState) : 99u;
			const bool actuallyFiring = (gs == 7 || gs == 8);
			if (actuallyFiring) {
				firedThisFrame.store(true, std::memory_order_relaxed);
				if (trace) {
					logger::info("[FPCameraOverhaul][Fire] weaponFire accepted (gunState={})", gs);
				}
			} else if (trace) {
				logger::info("[FPCameraOverhaul][Fire] weaponFire IGNORED (gunState={} is not kFire/kFireSighted)", gs);
			}
		} else if (name == "attackStop" || name == "bashStart" || name == "HitFrame") {
			meleeThisFrame.store(true, std::memory_order_relaxed);
		}

		// =====================================================================
		// SNEAK DETECTION (animation events)
		// =====================================================================
		// F4 emits sneak transition annotations from the player anim graph
		// when the actor's sneak/crouch state actually toggles. The exact name
		// can vary by skeleton & weapon (some emit "sneakStart", some
		// "tagSneakStart", some "SneakStart", some "crouchStart"), so we
		// accept all common variants. Only one fires per transition in
		// practice, so there's no double-trigger risk.
		//
		// Why anim events instead of polling `forceSneak`:
		//   - `forceSneak` is a *forced-by-script* flag, not the live state.
		//     It stays 0 even when the player crouches via input.
		//   - `ActorState::stance` is the live posture but its enum is
		//     undocumented — we still use it as a *secondary* signal in
		//     DetectActions (see the stance-change polling below), but anim
		//     events are the authoritative trigger here.
		// =====================================================================
		else if (name == "sneakStateEnter" || name == "sneakStart" ||
				 name == "SneakStart" || name == "tagSneakStart" ||
				 name == "tagCrouchStart" || name == "crouchStart" ||
				 name == "tagCrouchEnter") {
			sneakStartedThisFrame.store(true, std::memory_order_relaxed);
			if (trace) {
				logger::info("[FPCameraOverhaul][Sneak] start event '{}'", name.c_str() ? name.c_str() : "?");
			}
		} else if (name == "sneakStateExit" || name == "sneakStop" ||
				   name == "SneakStop" || name == "tagSneakStop" ||
				   name == "tagCrouchStop" || name == "crouchStop" ||
				   name == "tagCrouchExit") {
			sneakStoppedThisFrame.store(true, std::memory_order_relaxed);
			if (trace) {
				logger::info("[FPCameraOverhaul][Sneak] stop event '{}'", name.c_str() ? name.c_str() : "?");
			}
		}
		return RE::BSEventNotifyControl::kContinue;
	}

	namespace HitCompatDetail
	{
		// Post-OG builds (NG and AE) share the NG HitData limb offset layout.
		[[nodiscard]] inline bool IsNextGenBuild()
		{
			return !REX::FModule::IsRuntimeOG();
		}

		// HeadshotsKillF4SE does NOT trust TESHitEvent::hasHitData (OG/NG mismatch).
		// Infer from HitData contents instead.
		[[nodiscard]] inline bool HitDataPopulated(const std::uint8_t* a_hd)
		{
			const auto weapon = *reinterpret_cast<const std::uintptr_t*>(a_hd + 0x58);
			const auto flags = *reinterpret_cast<const std::uint32_t*>(a_hd + 0xC4);
			return weapon != 0 || flags != 0;
		}

		[[nodiscard]] inline float HitDataTotalDamage(const std::uint8_t* a_hd)
		{
			if (IsNextGenBuild()) {
				return *reinterpret_cast<const float*>(a_hd + 0x94);
			}
			return *reinterpret_cast<const float*>(a_hd + 0x98);
		}

		enum HitFlag : std::uint32_t
		{
			kBash  = 1u << 1,
			kMelee = 1u << 5,
		};

		// HeadshotsKillF4SE HeadshotLogic::HasPlausibleImpactForAimFallback
		[[nodiscard]] inline bool HasPlausibleImpactForAimFallback(
			const std::uint8_t* a_hd, std::uint32_t a_projFormID)
		{
			if (HitDataTotalDamage(a_hd) > 0.001f) {
				return true;
			}
			if (a_projFormID != 0) {
				return true;
			}
			const float hx = *reinterpret_cast<const float*>(a_hd + 0x00);
			const float hy = *reinterpret_cast<const float*>(a_hd + 0x04);
			const float hz = *reinterpret_cast<const float*>(a_hd + 0x08);
			return std::fabs(hx) + std::fabs(hy) + std::fabs(hz) > 1.0f;
		}

		// HeadshotsKillF4SE HeadshotLogic::DetectHeadshotFromAim (player as victim).
		[[nodiscard]] inline bool DetectHeadshotFromAim(RE::Actor* a_victim, RE::Actor* a_attacker)
		{
			if (!a_victim || !a_attacker) {
				return false;
			}

			RE::NiPoint3 eyePos{};
			RE::NiPoint3 eyeDir{};
			try {
				a_attacker->GetEyeVector(eyePos, eyeDir, false);
			} catch (...) {
				return false;
			}

			const float dirLen = std::sqrt(
				eyeDir.x * eyeDir.x + eyeDir.y * eyeDir.y + eyeDir.z * eyeDir.z);
			if (dirLen < 0.001f) {
				return false;
			}
			eyeDir.x /= dirLen;
			eyeDir.y /= dirLen;
			eyeDir.z /= dirLen;

			auto* obj3D = a_victim->Get3D();
			if (!obj3D) {
				return false;
			}

			static constexpr const char* kHeadNames[] = {
				"Head", "HEAD", "head", "Head_skin",
				"FaceTargetSource", "NPC Head [Head]",
				"Mirelurk_HeadOne", "Mirelurk_Head",
				"radScorpion_Head", "Bug_HeadJaw", "Bug_Head",
			};

			RE::NiPoint3 headPos{};
			bool foundHead = false;
			for (auto* name : kHeadNames) {
				const RE::BSFixedString fname{ name };
				if (auto* node = obj3D->GetObjectByName(fname)) {
					headPos = node->world.translate;
					foundHead = true;
					break;
				}
			}
			if (!foundHead) {
				return false;
			}

			const float toHeadX = headPos.x - eyePos.x;
			const float toHeadY = headPos.y - eyePos.y;
			const float toHeadZ = headPos.z - eyePos.z;

			const float t = toHeadX * eyeDir.x + toHeadY * eyeDir.y + toHeadZ * eyeDir.z;
			if (t < 0.0f) {
				return false;
			}

			const float closestX = eyePos.x + eyeDir.x * t;
			const float closestY = eyePos.y + eyeDir.y * t;
			const float closestZ = eyePos.z + eyeDir.z * t;

			const float dx = closestX - headPos.x;
			const float dy = closestY - headPos.y;
			const float dz = closestZ - headPos.z;
			const float distSq = dx * dx + dy * dy + dz * dz;

			constexpr float kHeadRadius = 20.0f;
			return distSq <= (kHeadRadius * kHeadRadius);
		}
	}  // namespace HitCompatDetail

	std::uint32_t HitEventSink::GetDamageLimb(const std::uint8_t* a_hitData)
	{
		const std::size_t offset = HitCompatDetail::IsNextGenBuild() ? 0xD4 : 0xD0;
		return *reinterpret_cast<const std::uint32_t*>(a_hitData + offset);
	}

	bool HitEventSink::IsHeadLimb(std::uint32_t a_limb)
	{
		return a_limb == 1u || a_limb == 2u;
	}

	RE::BSEventNotifyControl HitEventSink::ProcessEvent(
		const RE::TESHitEvent& a_event,
		RE::BSTEventSource<RE::TESHitEvent>*)
	{
		auto* player = RE::PlayerCharacter::GetSingleton();
		auto* target = a_event.target.get();
		if (!player || !target || target != static_cast<RE::TESObjectREFR*>(player)) {
			return RE::BSEventNotifyControl::kContinue;
		}

		hitThisFrame.store(true, std::memory_order_relaxed);

		const auto* hdBytes = reinterpret_cast<const std::uint8_t*>(&a_event.hitData);
		const bool populated = HitCompatDetail::HitDataPopulated(hdBytes);

		bool headshot = false;
		std::uint32_t limb = 0xFFFFFFFFu;
		if (populated) {
			limb = GetDamageLimb(hdBytes);
			headshot = IsHeadLimb(limb);
		} else {
			// Projectile / HitData quirks (HeadshotsKillF4SE): sparse HitData —
			// only infer headshot from aim when impact looks real, and skip bash
			// / melee noise that would false-positive with crosshair on head.
			const auto flags = *reinterpret_cast<const std::uint32_t*>(hdBytes + 0xC4);
			if ((flags & (HitCompatDetail::kBash | HitCompatDetail::kMelee)) == 0 &&
				HitCompatDetail::HasPlausibleImpactForAimFallback(hdBytes, a_event.projectileFormID)) {
				auto* victim = static_cast<RE::Actor*>(target);
				auto* attacker = a_event.cause ? a_event.cause->As<RE::Actor>() : nullptr;
				headshot = HitCompatDetail::DetectHeadshotFromAim(victim, attacker);
			}
		}

		if (headshot) {
			headshotThisFrame.store(true, std::memory_order_relaxed);
		}

		auto* settings = Settings::GetSingleton();
		if (settings && settings->debugLogging) {
			const char* mat = a_event.material.c_str();
			logger::info("[FPCameraOverhaul][HitEvent] Player hit! attacker={:X} source={:08X} proj={:08X} mat='{}' limb={} headshot={} hitDataPopulated={}",
				a_event.cause ? a_event.cause->GetFormID() : 0,
				a_event.sourceFormID,
				a_event.projectileFormID,
				(mat && *mat) ? mat : "",
				populated ? static_cast<int>(limb) : -1,
				headshot,
				populated);
		}

		return RE::BSEventNotifyControl::kContinue;
	}

	namespace PlayerAnimGraphHook
	{
		// PlayerCharacter inherits BSTEventSink<BSAnimationGraphEvent> at
		// offset 0x38. ProcessEvent is vtable slot 1. Patching that slot
		// observes every graph event without the OG-only
		// GetEventSourcePointersFromGraph relocation (same approach as
		// FPGunplayOverhaul / HaBCR).
		using FnProcessEvent = RE::BSEventNotifyControl (*)(
			void*, const RE::BSAnimationGraphEvent&,
			RE::BSTEventSource<RE::BSAnimationGraphEvent>*);

		static FnProcessEvent s_original = nullptr;
		static bool s_installed = false;

		static RE::BSEventNotifyControl HookedProcessEvent(
			void* a_self,
			const RE::BSAnimationGraphEvent& a_event,
			RE::BSTEventSource<RE::BSAnimationGraphEvent>* a_source)
		{
			CameraSettleManager::GetSingleton()->HandleAnimationEvent(a_event, a_source);
			return s_original ? s_original(a_self, a_event, a_source) :
				RE::BSEventNotifyControl::kContinue;
		}

		static bool Install()
		{
			if (s_installed) {
				return true;
			}

			auto* player = RE::PlayerCharacter::GetSingleton();
			if (!player) {
				logger::error("[FPCameraOverhaul] PlayerCharacter singleton is null; anim graph hook skipped");
				return false;
			}

			auto* sink = reinterpret_cast<void*>(
				reinterpret_cast<std::uintptr_t>(player) + 0x38);
			const uintptr_t vtable = *reinterpret_cast<uintptr_t*>(sink);
			const uintptr_t addr = vtable + 0x8;

			std::memcpy(&s_original, reinterpret_cast<void*>(addr), sizeof(void*));

			const uintptr_t hookAddr = reinterpret_cast<uintptr_t>(&HookedProcessEvent);
			DWORD oldProtect = 0;
			if (!::VirtualProtect(reinterpret_cast<void*>(addr), sizeof(void*),
					PAGE_EXECUTE_READWRITE, &oldProtect)) {
				logger::error("[FPCameraOverhaul] VirtualProtect failed for anim graph hook");
				return false;
			}
			std::memcpy(reinterpret_cast<void*>(addr), &hookAddr, sizeof(void*));
			::VirtualProtect(reinterpret_cast<void*>(addr), sizeof(void*), oldProtect, &oldProtect);

			s_installed = true;
			logger::info("[FPCameraOverhaul] Hooked player BSTEventSink<BSAnimationGraphEvent>::ProcessEvent "
				"(vtable=0x{:X}, original=0x{:X})",
				vtable, reinterpret_cast<uintptr_t>(s_original));
			return true;
		}
	}

	void CameraSettleManager::HandleAnimationEvent(
		const RE::BSAnimationGraphEvent& a_event,
		RE::BSTEventSource<RE::BSAnimationGraphEvent>* a_source)
	{
		animEventSink.ProcessEvent(a_event, a_source);
	}

	void CameraSettleManager::RegisterAnimEventSink()
	{
		if (PlayerAnimGraphHook::Install()) {
			animEventSink.registered = true;
		}
	}

	void CameraSettleManager::RegisterHitEventSink()
	{
		if (hitEventSink.registered) {
			return;
		}
		if (auto* source = RE::TESHitEvent::GetEventSource()) {
			source->RegisterSink(&hitEventSink);
			hitEventSink.registered = true;
			logger::info("[FPCameraOverhaul] Registered TESHitEvent sink (event-based hit detection)");
		} else {
			logger::error("[FPCameraOverhaul] TESHitEvent::GetEventSource() returned null");
		}
	}

	void CameraSettleManager::OnGameLoaded()
	{
		// Anim graph hook is a one-time vtable patch and survives graph rebuilds.
		RegisterAnimEventSink();
		RegisterHitEventSink();
		vatsSuppressionActive = false;
		Reset();
	}

	bool CameraSettleManager::IsFirstPerson(RE::PlayerCamera* a_camera) const
	{
		if (!a_camera || !a_camera->currentState) {
			return false;
		}
		const auto stateID = a_camera->currentState->id;
		return stateID == RE::CameraStates::kFirstPerson || stateID == RE::CameraStates::kIronSights;
	}

	bool CameraSettleManager::IsVATSCamera(RE::PlayerCamera* a_camera) const
	{
		return a_camera && a_camera->currentState &&
			a_camera->currentState->id == RE::CameraStates::kVATS;
	}

	bool CameraSettleManager::IsADS(RE::PlayerCamera* a_camera) const
	{
		auto* player = RE::PlayerCharacter::GetSingleton();
		if (player) {
			const auto gunState = static_cast<std::uint32_t>(player->gunState);
			if (gunState == 6 || gunState == 8) {
				return true;
			}
		}
		return a_camera && a_camera->currentState && a_camera->currentState->id == RE::CameraStates::kIronSights;
	}

	bool CameraSettleManager::IsScoped(RE::PlayerCharacter* a_player, RE::PlayerCamera* a_camera) const
	{
		if (!IsADS(a_camera)) {
			return false;
		}

		auto* instanceData = GetEquippedWeaponInstanceData(a_player);
		auto* weaponData = static_cast<RE::TESObjectWEAP::InstanceData*>(instanceData);
		return weaponData && weaponData->zoomData != nullptr;
	}

	bool CameraSettleManager::IsInAir(RE::PlayerCharacter* a_player) const
	{
		if (!a_player) {
			return false;
		}

		if (a_player->currentProcess && a_player->currentProcess->middleHigh &&
			a_player->currentProcess->middleHigh->charController) {
			using HkStateType = RE::hknpCharacterState::hknpCharacterStateType;
			const auto state = a_player->currentProcess->middleHigh->charController->context.m_currentState;
			return state == HkStateType::kJumping || state == HkStateType::kInAir;
		}

		return a_player->flyState != 0;
	}

	RE::TESBoundObject* CameraSettleManager::GetEquippedWeaponBase(RE::PlayerCharacter* a_player) const
	{
		if (!a_player || !a_player->currentProcess || !a_player->currentProcess->middleHigh) {
			return nullptr;
		}

		auto* middleHigh = a_player->currentProcess->middleHigh;
		RE::BSAutoLock lock{ middleHigh->equippedItemsLock };
		for (auto& equipped : middleHigh->equippedItems) {
			auto* form = equipped.item.object;
			if (form && form->GetFormID() != 0 && form->formType == RE::ENUM_FORM_ID::kWEAP) {
				return static_cast<RE::TESBoundObject*>(form);
			}
		}
		return nullptr;
	}

	RE::TBO_InstanceData* CameraSettleManager::GetEquippedWeaponInstanceData(RE::PlayerCharacter* a_player) const
	{
		if (!a_player || !a_player->currentProcess || !a_player->currentProcess->middleHigh) {
			return nullptr;
		}

		auto* middleHigh = a_player->currentProcess->middleHigh;
		RE::BSAutoLock lock{ middleHigh->equippedItemsLock };
		for (auto& equipped : middleHigh->equippedItems) {
			auto* form = equipped.item.object;
			if (form && form->formType == RE::ENUM_FORM_ID::kWEAP && equipped.item.instanceData) {
				return equipped.item.instanceData.get();
			}
		}
		return nullptr;
	}

	bool CameraSettleManager::WeaponHasKeyword(RE::TESBoundObject* a_base, RE::TBO_InstanceData* a_instanceData, const char* a_keyword) const
	{
		auto* keyword = RE::TESForm::GetFormByEditorID<RE::BGSKeyword>(a_keyword);
		auto* weapon = a_base ? a_base->As<RE::TESObjectWEAP>() : nullptr;
		if (!keyword || !weapon) {
			return false;
		}

		if (weapon->HasKeyword(keyword, a_instanceData)) {
			return true;
		}

		if (a_instanceData) {
			auto* instanceKeywords = a_instanceData->GetKeywordData();
			return instanceKeywords && instanceKeywords->HasKeyword(keyword, nullptr);
		}

		return false;
	}

	bool CameraSettleManager::IsWeaponAutomatic(RE::PlayerCharacter* a_player) const
	{
		auto* instanceData = GetEquippedWeaponInstanceData(a_player);
		auto* weaponData = static_cast<RE::TESObjectWEAP::InstanceData*>(instanceData);
		return weaponData && weaponData->flags.any(RE::WEAPON_FLAGS::kAutomatic);
	}

	WeaponClass CameraSettleManager::DetectWeaponClass(RE::PlayerCharacter* a_player) const
	{
		auto* base = GetEquippedWeaponBase(a_player);
		auto* instanceData = GetEquippedWeaponInstanceData(a_player);
		if (!base) {
			return WeaponClass::None;
		}

		auto hasKeyword = [&](const char* a_keyword) {
			return WeaponHasKeyword(base, instanceData, a_keyword);
		};

		if (hasKeyword("WeaponTypeMelee") || hasKeyword("WeaponTypeUnarmed")) {
			return WeaponClass::Melee;
		}
		if (hasKeyword("WeapTypeShotgun")) {
			return WeaponClass::Shotgun;
		}
		if (hasKeyword("WeapTypeMG") || hasKeyword("WeaponTypeLauncher") || hasKeyword("WeaponTypeMissile") || hasKeyword("WeaponTypeFlamer")) {
			return WeaponClass::Heavy;
		}
		if (hasKeyword("WeaponTypeLaser") || hasKeyword("WeaponTypePlasma") || hasKeyword("WeaponTypeInstitute")) {
			return WeaponClass::Energy;
		}
		if (hasKeyword("WeapTypePistol")) {
			return WeaponClass::Pistol;
		}
		if (hasKeyword("WeapTypeRifle") || hasKeyword("WeaponTypeGun")) {
			return WeaponClass::Rifle;
		}
		return WeaponClass::None;
	}

	float CameraSettleManager::GetWeaponClassMultiplier(WeaponClass a_class, Settings* a_settings) const
	{
		switch (a_class) {
		case WeaponClass::Pistol:
			return a_settings->fire.pistolMultiplier;
		case WeaponClass::Rifle:
			return a_settings->fire.rifleMultiplier;
		case WeaponClass::Shotgun:
			return a_settings->fire.shotgunMultiplier;
		case WeaponClass::Heavy:
			return a_settings->fire.heavyMultiplier;
		case WeaponClass::Energy:
			return a_settings->fire.energyMultiplier;
		default:
			return 1.0f;
		}
	}

	void CameraSettleManager::ApplyImpulse(SpringState& a_state, PendingBlend& a_blend, const ActionSettings& a_settings, float a_multiplier, Settings* a_settingsSingleton, ActionType a_actionType)
	{
		if (!a_settings.enabled || a_multiplier <= 0.0f || a_settings.multiplier <= 0.0f) {
			if (a_settingsSingleton->debugLogging && a_actionType != ActionType::kTotal) {
				logger::info("[FPCameraOverhaul][Action] {} SKIPPED (enabled={} mult={:.3f} settingsMult={:.3f})",
					ActionTypeName(a_actionType), a_settings.enabled, a_multiplier, a_settings.multiplier);
			}
			return;
		}

		const float total = a_multiplier * a_settings.multiplier;
		const float posMult = a_settings.positionStrength * total;
		const float rotMult = a_settings.rotationStrength * DEG_TO_RAD * total;
		const RE::NiPoint3 posImpulse{
			a_settings.impulseX * posMult,
			a_settings.impulseY * posMult,
			a_settings.impulseZ * posMult
		};
		const RE::NiPoint3 rotImpulse{
			a_settings.rotImpulseX * rotMult,
			a_settings.rotImpulseY * rotMult,
			a_settings.rotImpulseZ * rotMult
		};

		if (a_settings.blendTime <= 0.001f) {
			a_state.positionVelocity = a_state.positionVelocity + posImpulse;
			a_state.rotationVelocity = a_state.rotationVelocity + rotImpulse;
		} else {
			if (a_blend.active) {
				const float remaining = 1.0f - a_blend.progress;
				a_state.positionVelocity = a_state.positionVelocity + a_blend.posImpulse * remaining;
				a_state.rotationVelocity = a_state.rotationVelocity + a_blend.rotImpulse * remaining;
			}
			a_blend.active = true;
			a_blend.progress = 0.0f;
			a_blend.duration = a_settings.blendTime;
			a_blend.posImpulse = posImpulse;
			a_blend.rotImpulse = rotImpulse;
		}

		if (a_settingsSingleton->debugLogging) {
			const char* mode = (a_settings.blendTime <= 0.001f) ? "instant" : "blend";
			logger::info("[FPCameraOverhaul][Action] {} FIRED "
				"mult={:.3f} mode={} "
				"pos=({:.4f},{:.4f},{:.4f}) rot=({:.4f},{:.4f},{:.4f})",
				ActionTypeName(a_actionType),
				total, mode,
				posImpulse.x, posImpulse.y, posImpulse.z,
				rotImpulse.x / DEG_TO_RAD, rotImpulse.y / DEG_TO_RAD, rotImpulse.z / DEG_TO_RAD);
		}
	}

	void CameraSettleManager::UpdateBlend(SpringState& a_state, PendingBlend& a_blend, float a_delta)
	{
		if (!a_blend.active || a_delta <= 0.0f) {
			return;
		}

		const float previous = a_blend.progress;
		a_blend.progress += a_delta / std::max(a_blend.duration, 0.001f);
		const float step = std::min(a_blend.progress, 1.0f) - previous;
		a_state.positionVelocity = a_state.positionVelocity + a_blend.posImpulse * step;
		a_state.rotationVelocity = a_state.rotationVelocity + a_blend.rotImpulse * step;

		if (a_blend.progress >= 1.0f) {
			a_blend.Reset();
		}
	}

	void CameraSettleManager::UpdateSpring(SpringState& a_state, const ActionSettings& a_settings, float a_delta, Settings* a_settingsSingleton)
	{
		if (a_delta <= 0.0f) {
			return;
		}

		const int substeps = std::clamp(a_settingsSingleton->springSubsteps, 1, 8);
		const float dt = std::min(a_delta / static_cast<float>(substeps), MAX_SUBSTEP);
		const float settling = std::clamp((sustainedFireTime > 0.0f ? 0.0f : 1.0f), 0.0f, 1.0f);
		const float damping = a_settings.damping * (1.0f + (a_settingsSingleton->settleDampingMult - 1.0f) * settling);

		for (int i = 0; i < substeps; ++i) {
			auto integrate = [&](float& offset, float& velocity) {
				const float force = -a_settings.stiffness * offset - damping * velocity;
				velocity += force * dt;
				offset += velocity * dt;
				if (std::abs(offset) < 0.00001f && std::abs(velocity) < 0.00001f) {
					offset = 0.0f;
					velocity = 0.0f;
				}
			};

			integrate(a_state.positionOffset.x, a_state.positionVelocity.x);
			integrate(a_state.positionOffset.y, a_state.positionVelocity.y);
			integrate(a_state.positionOffset.z, a_state.positionVelocity.z);
			integrate(a_state.rotationOffset.x, a_state.rotationVelocity.x);
			integrate(a_state.rotationOffset.y, a_state.rotationVelocity.y);
			integrate(a_state.rotationOffset.z, a_state.rotationVelocity.z);
		}

		a_state.positionOffset = ClampVector(a_state.positionOffset, 30.0f);
		a_state.rotationOffset = ClampVector(a_state.rotationOffset, 25.0f * DEG_TO_RAD);
	}

	ActionType CameraSettleManager::DetectMovementAction(RE::PlayerCharacter*) const
	{
		auto* controls = RE::PlayerControls::GetSingleton();
		if (!controls) {
			return ActionType::kTotal;
		}

		const auto& move = controls->data.moveInputVec;
		const float absX = std::abs(move.x);
		const float absY = std::abs(move.y);
		if (absX < 0.15f && absY < 0.15f) {
			return ActionType::kTotal;
		}

		const bool running = std::sqrt(absX * absX + absY * absY) > 0.72f;
		if (absY >= absX) {
			if (move.y >= 0.0f) {
				return running ? ActionType::RunForward : ActionType::WalkForward;
			}
			return running ? ActionType::RunBackward : ActionType::WalkBackward;
		}

		if (move.x >= 0.0f) {
			return running ? ActionType::RunRight : ActionType::WalkRight;
		}
		return running ? ActionType::RunLeft : ActionType::WalkLeft;
	}

	void CameraSettleManager::StartFovPunch(float a_strengthPercent)
	{
		fovPunchTimer = 0.0f;
		fovPunchDuration = std::max(Settings::GetSingleton()->fovPunchDuration, 0.05f);
		fovPunchStrength = std::clamp(a_strengthPercent / 100.0f, 0.0f, 0.5f);
		fovPunchValue = 0.0f;
	}

	float CameraSettleManager::StartLandingShake(float a_fallHeight, float a_airTime, bool& a_outFired)
	{
		a_outFired = false;
		const auto& ls = Settings::GetSingleton()->landingShake;

		// Record every landing, including ones too small to shake — the menu
		// readout is how the thresholds get tuned, so it has to show the drops
		// that currently produce nothing.
		lastFallHeight = a_fallHeight;
		lastFallAirTime = a_airTime;

		// Normalize both possible inputs to 0..1 over their configured window,
		// then pick according to the scale mode. Either input on its own can be
		// fooled (an air time by a slow float down, a height by a controlled
		// descent), so kGreater takes whichever reads higher.
		const float heightT = std::clamp(
			(a_fallHeight - ls.minHeight) / std::max(ls.maxHeight - ls.minHeight, 1.0f), 0.0f, 1.0f);
		const float airT = std::clamp(
			(a_airTime - ls.minAirTime) / std::max(ls.maxAirTime - ls.minAirTime, 0.01f), 0.0f, 1.0f);

		float t = 0.0f;
		switch (ls.scaleMode) {
		case LandingShakeSettings::kAirTime:
			t = airT;
			// Below the air-time floor there is nothing to shake for.
			if (a_airTime < ls.minAirTime) return 0.0f;
			break;
		case LandingShakeSettings::kGreater:
			t = std::max(heightT, airT);
			if (a_fallHeight < ls.minHeight && a_airTime < ls.minAirTime) return 0.0f;
			break;
		case LandingShakeSettings::kFallHeight:
		default:
			t = heightT;
			if (a_fallHeight < ls.minHeight) return 0.0f;
			break;
		}

		// Shape the ramp, then map it onto the min..max strength window.
		const float shaped = std::pow(t, ls.curveExponent);
		const float strength = ls.minScale + (ls.maxScale - ls.minScale) * shaped;

		if (!ls.enabled || strength <= 0.0f || ls.intensity <= 0.0f) {
			return shaped;
		}

		landingShakeStrength = strength * ls.intensity;
		landingShakeDuration = std::max(ls.duration + ls.durationHeightBonus * shaped, 0.05f);
		landingShakeTimer = 0.0f;
		landingShakeEnvelope = 1.0f;
		landingShakePhase = 0.0f;
		landingShakeSeed = Hash32(g_rng());
		// Scatter the starting phase and each axis' amplitude so repeat landings
		// on the same ledge never play back identically.
		landingShakePhaseOffset = ls.randomization > 0.0f ? RandFloat(0.0f, 2.0f * PI) : 0.0f;
		for (auto& jitter : landingShakeJitter) {
			jitter = 1.0f + RandFloat(-1.0f, 1.0f) * ls.randomization * 0.5f;
		}

		if (ls.fovPunchEnabled) {
			StartFovPunch(ls.fovPunchStrength * shaped);
		}
		a_outFired = true;

		if (Settings::GetSingleton()->debugLogging) {
			logger::info("[FPCameraOverhaul][LandingShake] fall={:.1f}u air={:.2f}s t={:.2f} strength={:.2f} dur={:.2f}s",
				a_fallHeight, a_airTime, shaped, landingShakeStrength, landingShakeDuration);
		}

		return shaped;
	}

	void CameraSettleManager::TestLandingShake(float a_fallHeight)
	{
		const auto& ls = Settings::GetSingleton()->landingShake;
		const float height = std::max(a_fallHeight, ls.minHeight);
		// Feed an air time sitting at the same point of its own window as the
		// height does, so the preview matches whichever scale mode is selected.
		const float t = std::clamp(
			(height - ls.minHeight) / std::max(ls.maxHeight - ls.minHeight, 1.0f), 0.0f, 1.0f);
		const float previewAirTime = ls.minAirTime + (ls.maxAirTime - ls.minAirTime) * t;
		bool fired = false;
		StartLandingShake(height, previewAirTime, fired);
	}

	void CameraSettleManager::UpdateLandingShake(float a_delta, RE::NiPoint3& a_pos, RE::NiPoint3& a_rot,
		bool a_ads, bool a_scoped, bool a_sneaking)
	{
		if (landingShakeStrength <= 0.0f || landingShakeDuration <= 0.0f) {
			return;
		}

		const auto& ls = Settings::GetSingleton()->landingShake;
		if (!ls.enabled) {
			// Toggled off mid-shake: stop cleanly rather than freezing an offset.
			landingShakeStrength = 0.0f;
			landingShakeEnvelope = 0.0f;
			return;
		}

		landingShakeTimer += a_delta;
		const float t = std::clamp(landingShakeTimer / landingShakeDuration, 0.0f, 1.0f);

		float env = 0.0f;
		switch (ls.decayCurve) {
		case LandingShakeSettings::kLinear:
			env = 1.0f - t;
			break;
		case LandingShakeSettings::kSmooth:
			env = 1.0f - SmoothStep(t);
			break;
		case LandingShakeSettings::kExponential:
		default: {
			// Normalized so the curve reaches exactly 0 at t=1 — an un-normalized
			// exp() would still be non-zero when the timer expires and pop.
			const float tail = std::exp(-ls.decayRate);
			env = (std::exp(-ls.decayRate * t) - tail) / std::max(1.0f - tail, 0.0001f);
			break;
		}
		}
		env = std::clamp(env, 0.0f, 1.0f);
		landingShakeEnvelope = env;

		if (t >= 1.0f || env <= 0.0001f) {
			landingShakeStrength = 0.0f;
			landingShakeEnvelope = 0.0f;
			landingShakeTimer = 0.0f;
			landingShakeDuration = 0.0f;
			landingShakePhase = 0.0f;
			return;
		}

		// Bleed off speed as the shake dies so it winds down instead of buzzing
		// at full pitch right up to the cut-off.
		const float freq = std::max(ls.frequency * (1.0f - ls.frequencyFalloff * t), 0.1f);
		landingShakePhase += a_delta * freq * PI * 2.0f;

		float contextScale = 1.0f;
		if (a_ads) {
			contextScale *= ls.adsScale;
			if (a_scoped) {
				contextScale *= ls.scopedScale;
			}
		}
		if (a_sneaking) {
			contextScale *= ls.sneakScale;
		}

		const float amp = landingShakeStrength * env * contextScale;
		if (amp <= 0.0001f) {
			return;
		}

		// Detuned per-axis phases (irrational-ish ratios, same trick as the idle
		// and slide noise) so the six axes never line up into one visible wobble.
		const float base = landingShakePhase + landingShakePhaseOffset;
		const float noiseT = landingShakePhase / (2.0f * PI);
		auto wave = [&](float a_phaseMult, float a_phaseShift, float a_noiseMult, std::uint32_t a_stream) {
			return ShakeWave(ls.waveform, base * a_phaseMult + a_phaseShift, noiseT * a_noiseMult,
				landingShakeSeed + a_stream * 7919u);
		};

		a_pos.x += wave(1.13f, 0.0f, 1.00f, 0) * ls.posAmpX * landingShakeJitter[0] * amp;
		a_pos.y += wave(0.89f, 1.7f, 0.83f, 1) * ls.posAmpY * landingShakeJitter[1] * amp;
		a_pos.z += wave(1.00f, 0.4f, 1.21f, 2) * ls.posAmpZ * landingShakeJitter[2] * amp;

		// Rotation axis convention matches the impulses: x = pitch, y = roll, z = yaw.
		a_rot.x += wave(1.00f, 0.9f, 1.07f, 3) * ls.rotAmpPitch * landingShakeJitter[3] * DEG_TO_RAD * amp;
		a_rot.y += wave(0.77f, 2.3f, 0.91f, 4) * ls.rotAmpRoll * landingShakeJitter[4] * DEG_TO_RAD * amp;
		a_rot.z += wave(1.31f, 1.1f, 1.13f, 5) * ls.rotAmpYaw * landingShakeJitter[5] * DEG_TO_RAD * amp;
	}

	void CameraSettleManager::DetectActions(RE::PlayerCharacter* a_player, float a_delta)
	{
		auto* settings = Settings::GetSingleton();
		const bool weaponDrawn = a_player->currentProcess ? a_player->GetWeaponMagicDrawn() : false;
		const float stateMult = weaponDrawn ? settings->weaponDrawnMult : settings->weaponHolsteredMult;
		const bool stateEnabled = weaponDrawn ? settings->weaponDrawnEnabled : settings->weaponHolsteredEnabled;
		if (!stateEnabled) {
			return;
		}

		const float globalMult = settings->globalIntensity * stateMult;
		const bool sprinting = (a_player->moveMode & 0x100) != 0;

		// =====================================================================
		// SNEAK DETECTION (rewritten — was getting stuck on "stop" because we
		// only re-evaluated when the stance VALUE changed; if the start anim
		// event fired but stop didn't and stance happened to be stable for a
		// frame, the manager would latch into "sneaking=true" forever.)
		// =====================================================================
		// We now derive `sneaking` EVERY frame:
		//   - Anim events override the derivation for that frame (highest priority).
		//   - Otherwise we read ActorState::stance live: 0 = standing, anything
		// =====================================================================
		// SNEAK derivation — animation events are the authoritative source.
		//
		// Neither moveMode bits (0x4, 0x200) nor stance polling reliably track
		// the sneak state in this game build. The animation graph fires
		// 'sneakStateEnter' when the player enters crouch and 'sneakStateExit'
		// when they stand up. We latch these into a persistent bool so the
		// state is preserved between events (not just on-the-frame-of-event).
		// =====================================================================
		const bool sneakStartedEvt = animEventSink.sneakStartedThisFrame.exchange(false, std::memory_order_relaxed);
		const bool sneakStoppedEvt = animEventSink.sneakStoppedThisFrame.exchange(false, std::memory_order_relaxed);
		// Update the persistent sneak latch from events. `sneaking` captures
		// the state BEFORE this frame's event so the impulse block below can
		// compare old vs new correctly.
		const bool sneakingBefore = wasSneaking;
		if (sneakStartedEvt) {
			wasSneaking = true;
		} else if (sneakStoppedEvt) {
			wasSneaking = false;
		}
		const bool sneaking = wasSneaking;

		const bool inAir = IsInAir(a_player);
		const bool ads = IsADS(RE::PlayerCamera::GetSingleton());
		const bool scoped = IsScoped(a_player, RE::PlayerCamera::GetSingleton());

		if (sprinting && !wasSprinting) {
			ApplyImpulse(movementSpring, movementBlend, settings->GetActionSettings(ActionType::SprintForward, weaponDrawn), globalMult, settings, ActionType::SprintForward);
		}
		wasSprinting = sprinting;

		if (sneaking != sneakingBefore) {
			const ActionType sneakAction = sneaking ? ActionType::Sneak : ActionType::UnSneak;
			ApplyImpulse(sneakSpring, sneakBlend, settings->GetActionSettings(sneakAction, weaponDrawn), globalMult, settings, sneakAction);
			if (settings->debugLogging) {
				logger::info("[FPCameraOverhaul][Sneak] transition {} -> {} (animEvent)",
					sneakingBefore, sneaking);
			}
		}

		// Fall-height tracking: remember the highest point of the airborne
		// stretch so the drop distance at touchdown is peak-to-ground, not
		// takeoff-to-ground (a jump straight up must not read as a fall).
		const float playerZ = a_player->GetPosition().z;
		if (inAir && !wasInAir) {
			airTime = 0.0f;
			fallPeakZ = playerZ;
			fallTracking = true;
			ApplyImpulse(jumpSpring, jumpBlend, settings->GetActionSettings(ActionType::Jump, weaponDrawn), globalMult, settings, ActionType::Jump);
		} else if (inAir) {
			airTime += a_delta;
			if (!fallTracking) {
				// Airborne without ever seeing the takeoff edge (game load,
				// teleport, first frame in the air): start measuring from here.
				fallPeakZ = playerZ;
				fallTracking = true;
			} else {
				fallPeakZ = std::max(fallPeakZ, playerZ);
			}
		} else if (wasInAir && landingCooldown <= 0.0f) {
			const float fallHeight = fallTracking ? std::max(fallPeakZ - playerZ, 0.0f) : 0.0f;
			fallTracking = false;

			// Fire the shake first: it owns its own thresholds and returns the
			// 0..1 height factor, which the Land impulse can optionally reuse.
			bool shakeFired = false;
			const float heightFactor = StartLandingShake(fallHeight, airTime, shakeFired);

			float landScale = 1.0f;
			if (settings->landingShake.applyToLandImpulse) {
				// Height-driven impulse: same base/air-time knobs, but the ramp
				// comes from how far the player actually dropped.
				landScale = heightFactor > 0.0f
					? settings->landBaseScale + settings->landAirTimeScale * heightFactor
					: 0.0f;
			} else if (settings->scaleJumpByAirTime) {
				if (airTime < settings->jumpMinAirTime) {
					landScale = 0.0f;
				} else {
					const float airT = std::clamp(airTime / settings->jumpMaxAirTimeScale, 0.0f, 1.0f);
					landScale = settings->landBaseScale + settings->landAirTimeScale * airT;
				}
			}
			if (landScale > 0.0f) {
				ApplyImpulse(jumpSpring, jumpBlend, settings->GetActionSettings(ActionType::Land, weaponDrawn), globalMult * landScale, settings, ActionType::Land);
			}
			if (landScale > 0.0f || shakeFired) {
				landingCooldown = 0.15f;
			}
		}
		wasInAir = inAir;

		currentMovementAction = sprinting ? ActionType::SprintForward : DetectMovementAction(a_player);
		if (currentMovementAction != ActionType::kTotal && currentMovementAction != lastMovementAction) {
			ActionType action = currentMovementAction;
			if (sneaking) {
				switch (action) {
				case ActionType::WalkForward: action = ActionType::SneakWalkForward; break;
				case ActionType::WalkBackward: action = ActionType::SneakWalkBackward; break;
				case ActionType::WalkLeft: action = ActionType::SneakWalkLeft; break;
				case ActionType::WalkRight: action = ActionType::SneakWalkRight; break;
				case ActionType::RunForward: action = ActionType::SneakRunForward; break;
				case ActionType::RunBackward: action = ActionType::SneakRunBackward; break;
				case ActionType::RunLeft: action = ActionType::SneakRunLeft; break;
				case ActionType::RunRight: action = ActionType::SneakRunRight; break;
				default: break;
				}
			}
			ApplyImpulse(movementSpring, movementBlend, settings->GetActionSettings(action, weaponDrawn), globalMult, settings, action);
		}
		lastMovementAction = currentMovementAction;

		const bool fireEvent = animEventSink.firedThisFrame.exchange(false, std::memory_order_relaxed);
		// kFire (7) = hipfire firing, kFireSighted (8) = ADS firing.
		// Both are valid "trigger pulled, round is going off" states. The
		// previous code only checked 8, which meant hipfire never registered
		// either as a fire impulse or as a "sustained fire" gate for auto.
		const auto gunStateValue = static_cast<std::uint32_t>(a_player->gunState);
		const bool gunStateFiring = (gunStateValue == 7 || gunStateValue == 8);
		const bool firing = settings->fire.enabled && (fireEvent || gunStateFiring);

		// Periodic state-change diagnostics (rate-limited, opt-in).
		if (settings->debugLogging) {
			stateLogTimer += a_delta;
			const bool gunStateChanged = (lastLoggedGunState != 0xFFu && gunStateValue != lastLoggedGunState);
			if (gunStateChanged || (firing && stateLogTimer >= 0.5f)) {
				logger::info("[FPCameraOverhaul][State] gunState {} -> {} (firing={}, fireEvt={}, automatic={}, ads={}, scoped={})",
					lastLoggedGunState == 0xFFu ? 99 : lastLoggedGunState, gunStateValue,
					firing, fireEvent, IsWeaponAutomatic(a_player), ads, scoped);
				stateLogTimer = 0.0f;
			}
			lastLoggedGunState = gunStateValue;
		}
		const bool automatic = IsWeaponAutomatic(a_player);
		lastWeaponAutomatic = automatic;

		// =====================================================================
		// ADS ENTER / EXIT impulses
		// Apply a subtle camera kick on the frame the ADS state transitions.
		// Also dampen all spring states by a configurable factor so residual
		// sway from walking/firing doesn't carry into the aimed view.
		// =====================================================================
		auto dampenAllSprings = [&](float a_factor) {
			auto dampen = [&](SpringState& s) {
				s.positionVelocity.x *= a_factor; s.positionVelocity.y *= a_factor; s.positionVelocity.z *= a_factor;
				s.rotationVelocity.x *= a_factor; s.rotationVelocity.y *= a_factor; s.rotationVelocity.z *= a_factor;
				s.positionOffset.x   *= a_factor; s.positionOffset.y   *= a_factor; s.positionOffset.z   *= a_factor;
				s.rotationOffset.x   *= a_factor; s.rotationOffset.y   *= a_factor; s.rotationOffset.z   *= a_factor;
			};
			dampen(movementSpring); dampen(jumpSpring); dampen(sneakSpring);
			dampen(hitSpring);      dampen(fireSpring); dampen(adsSpring);
		};

		// Returns the weapon's sighted-transition duration, falling back to a
		// sensible default if unavailable or out of range.
		auto getSightedTransitionSeconds = [&]() -> float {
			auto* idata = GetEquippedWeaponInstanceData(a_player);
			if (idata) {
				auto* wid = static_cast<RE::TESObjectWEAP::InstanceData*>(idata);
				if (wid && wid->rangedData) {
					float t = wid->rangedData->sightedTransitionSeconds;
					if (t > 0.005f && t < 10.0f) return t;
				}
			}
			return 0.25f;
		};

		if (!lastADS && ads) {
			if (settings->adsTransitionDampenEnabled) {
				dampenAllSprings(settings->adsTransitionDampenFactor);
			}
			ApplyImpulse(adsSpring, adsBlend, settings->GetActionSettings(ActionType::ADSEnter, weaponDrawn), globalMult, settings, ActionType::ADSEnter);

			// Start procedural enter curve
			if (settings->adsEnterCurve.enabled) {
				float dur = settings->adsEnterCurve.duration > 0.0f
					? settings->adsEnterCurve.duration
					: getSightedTransitionSeconds();
				adsTransitionActive   = true;
				adsTransitionIsEnter  = true;
				adsTransitionTimer    = 0.0f;
				adsTransitionDuration = dur;
				adsTransitionProgress = 0.0f;
				if (settings->debugLogging)
					logger::info("[FPCameraOverhaul][ADS] Enter curve started, dur={:.3f}s", dur);
			}
		} else if (lastADS && !ads) {
			if (settings->adsTransitionDampenEnabled) {
				dampenAllSprings(settings->adsTransitionDampenFactor);
			}
			ApplyImpulse(adsSpring, adsBlend, settings->GetActionSettings(ActionType::ADSExit, weaponDrawn), globalMult, settings, ActionType::ADSExit);

			// Cancel enter curve if still active, start exit curve
			if (settings->adsExitCurve.enabled) {
				float dur = settings->adsExitCurve.duration > 0.0f
					? settings->adsExitCurve.duration
					: getSightedTransitionSeconds();
				adsTransitionActive   = true;
				adsTransitionIsEnter  = false;
				adsTransitionTimer    = 0.0f;
				adsTransitionDuration = dur;
				adsTransitionProgress = 0.0f;
				if (settings->debugLogging)
					logger::info("[FPCameraOverhaul][ADS] Exit curve started, dur={:.3f}s", dur);
			} else {
				adsTransitionActive = false;
			}
		}

		lastADS = ads;
		lastScoped = scoped;

		if (fireCooldown > 0.0f) {
			fireCooldown -= a_delta;
		}
		if (autoLoopTimer > 0.0f) {
			autoLoopTimer -= a_delta;
		}
		if (autoStopTimer > 0.0f) {
			autoStopTimer -= a_delta;
		}
		if (landingCooldown > 0.0f) {
			landingCooldown -= a_delta;
		}

		float fireMult = globalMult * GetWeaponClassMultiplier(DetectWeaponClass(a_player), settings);
		if (ads) {
			fireMult *= settings->fire.adsMultiplier;
		}
		if (scoped) {
			fireMult *= settings->fire.scopedMultiplier;
		}
		if (automatic) {
			fireMult *= settings->fire.automaticWeaponMultiplier;
		}

		if (firing) {
			sustainedFireTime += a_delta;
			autoStopTimer = settings->fire.autoStopGraceSeconds;
		} else {
			sustainedFireTime = std::max(0.0f, sustainedFireTime - a_delta * 2.5f);
		}

		if (firing && automatic) {
			if (!wasAutoFiring) {
				ApplyImpulse(fireSpring, fireBlend, settings->GetActionSettings(ActionType::FireAutoStart, weaponDrawn), fireMult, settings, ActionType::FireAutoStart);
				if (settings->fovPunchFireEnabled) {
					StartFovPunch(settings->fovPunchFireStrength);
				}
				autoLoopTimer = settings->fire.autoLoopInterval;
				if (settings->debugLogging) {
					logger::info("[FPCameraOverhaul][Fire] AutoStart (mult={:.2f})", fireMult);
				}
			} else if (autoLoopTimer <= 0.0f) {
				const float ramp = std::clamp(sustainedFireTime / settings->fire.autoRampSeconds, 0.0f, 1.0f);
				const float rampMult = 1.0f + (settings->fire.autoMaxMultiplier - 1.0f) * ramp;
				ApplyImpulse(fireSpring, fireBlend, settings->GetActionSettings(ActionType::FireAutoLoop, weaponDrawn), fireMult * rampMult, settings, ActionType::FireAutoLoop);
				autoLoopTimer = settings->fire.autoLoopInterval;
			}
			// Resuming fire cancels any pending autoStop from a previous burst.
			needsAutoStop = false;
		} else if (fireEvent && fireCooldown <= 0.0f) {
			ApplyImpulse(fireSpring, fireBlend, settings->GetActionSettings(ActionType::FireSemi, weaponDrawn), fireMult, settings, ActionType::FireSemi);
			if (settings->fovPunchFireEnabled) {
				StartFovPunch(settings->fovPunchFireStrength);
			}
			fireCooldown = settings->fire.semiMinInterval;
			if (settings->debugLogging) {
				logger::info("[FPCameraOverhaul][Fire] Semi (mult={:.2f})", fireMult);
			}
		}

		// =====================================================================
		// FIRE AUTO STOP — latched detection.
		// The previous code checked `wasAutoFiring && !firing && autoStopTimer<=0`,
		// but `wasAutoFiring` flips to false the SAME frame `firing` does, so the
		// condition only held for one frame — and on that frame autoStopTimer was
		// still >0 (it had been re-armed the previous frame while firing). Result:
		// the autoStop impulse was never applied. We now LATCH the fact that an
		// auto-fire run has ended (`needsAutoStop`), and apply the impulse once
		// the grace timer expires. The latch is also cleared if the player
		// resumes firing before the grace period elapses.
		//
		// We arm the latch from EITHER the live wasAutoFiring transition OR
		// any past frame in this DetectActions cycle where wasAutoFiring was
		// observed true. The "OR past frame" is captured by the latch surviving
		// across frames; the only thing that clears it is (a) firing resumes
		// (covered above) or (b) the autoStop impulse is finally applied.
		// =====================================================================
		const bool autoBurstEndedNow = wasAutoFiring && !firing;
		if (autoBurstEndedNow && !needsAutoStop) {
			needsAutoStop = true;
			if (settings->debugLogging) {
				logger::info("[FPCameraOverhaul][Fire] Auto burst ended, autoStop pending "
							 "(grace={:.2f}s, autoStopTimer={:.3f}s, settings.enabled={}, "
							 "fireSetting.enabled={}, fireMult={:.2f})",
					settings->fire.autoStopGraceSeconds, autoStopTimer,
					settings->fire.enabled,
					settings->GetActionSettings(ActionType::FireAutoStop, weaponDrawn).enabled,
					fireMult);
			}
		}
		if (needsAutoStop && !firing && autoStopTimer <= 0.0f) {
			const auto& autoStopSettings = settings->GetActionSettings(ActionType::FireAutoStop, weaponDrawn);
			ApplyImpulse(fireSpring, fireBlend, autoStopSettings, fireMult, settings, ActionType::FireAutoStop);
			needsAutoStop = false;
			if (settings->debugLogging) {
				logger::info("[FPCameraOverhaul][Fire] AutoStop fired "
							 "(mult={:.2f}, enabled={}, posStr={:.2f}, rotStr={:.2f}, "
							 "imp=({:.2f},{:.2f},{:.2f}), rotImp=({:.2f},{:.2f},{:.2f}))",
					fireMult, autoStopSettings.enabled,
					autoStopSettings.positionStrength, autoStopSettings.rotationStrength,
					autoStopSettings.impulseX, autoStopSettings.impulseY, autoStopSettings.impulseZ,
					autoStopSettings.rotImpulseX, autoStopSettings.rotImpulseY, autoStopSettings.rotImpulseZ);
			}
		}

		if (animEventSink.meleeThisFrame.exchange(false, std::memory_order_relaxed)) {
			ApplyImpulse(hitSpring, hitBlend, settings->GetActionSettings(ActionType::Hitting, weaponDrawn), globalMult, settings, ActionType::Hitting);
		}

		// =====================================================================
		// TAKING HIT — event-based via TESHitEvent (the C++ equivalent of
		// Papyrus OnHit / RegisterForHitEvent). Fires even in god mode.
		// If the hit was a headshot and the Headshot action is enabled, use
		// Headshot impulse values; otherwise fall back to TakingHit.
		// =====================================================================
		if (hitCooldown > 0.0f) {
			hitCooldown -= a_delta;
		}

		if (hitEventSink.hitThisFrame.exchange(false, std::memory_order_relaxed) && hitCooldown <= 0.0f) {
			const bool wasHeadshot = hitEventSink.headshotThisFrame.exchange(false, std::memory_order_relaxed);
			const auto& headshotSettings = settings->GetActionSettings(ActionType::Headshot, weaponDrawn);
			const bool useHeadshot = wasHeadshot && headshotSettings.enabled;
			const ActionType hitAction = useHeadshot ? ActionType::Headshot : ActionType::TakingHit;
			const auto& baseHit = settings->GetActionSettings(hitAction, weaponDrawn);
			const auto randomHit = RandomizeHitImpulse(baseHit, settings->hitRandomization);
			ApplyImpulse(hitSpring, hitBlend, randomHit, globalMult, settings, hitAction);
			hitCooldown = 0.15f;
			if (settings->debugLogging)
				logger::info("[FPCameraOverhaul][Hit] {} impulse (TESHitEvent, headshot={}, rand={:.2f})",
					useHeadshot ? "Headshot" : "TakingHit", wasHeadshot, settings->hitRandomization);
		} else {
			hitEventSink.headshotThisFrame.store(false, std::memory_order_relaxed);
		}

		wasFiring = firing;
		wasAutoFiring = firing && automatic;
		wasWeaponDrawn = weaponDrawn;
	}

	void CameraSettleManager::UpdateFov(RE::PlayerCamera* a_camera, Settings* a_settings, float a_delta, bool a_sprinting)
	{
		if (!a_camera) {
			return;
		}

		// =====================================================================
		// BASE FOV TRACKING
		// Strip our last offset to recover the engine's raw worldFOV value,
		// then detect if the engine changed the base legitimately (ADS zoom,
		// menu transition, another mod, etc.) and absorb the new value.
		// We always write back lastAppliedFovOffset (even when zero) to prevent
		// the drift bug where a decaying punch leaves a stale non-zero residual
		// that gets subtracted again on every subsequent frame.
		// =====================================================================
		const float rawFov = a_camera->worldFOV - lastAppliedFovOffset;
		if (!baseFovReady) {
			// First time in first person — capture whatever the engine has.
			baseFov = rawFov;
			lastEngineFov = rawFov;
			baseFovReady = true;
		} else {
			// If the engine moved worldFOV by more than 0.1° independent of us
			// (ADS zoom, another plugin, game setting change), absorb the new base.
			const float engineDelta = std::abs(rawFov - lastEngineFov);
			if (engineDelta > 0.1f) {
				baseFov = rawFov;
				if (a_settings->debugLogging) {
					logger::info("[FPCameraOverhaul][FOV] Engine changed base FOV: {:.2f} → {:.2f} (delta={:.2f})",
						lastEngineFov, rawFov, rawFov - lastEngineFov);
				}
			}
		}
		lastEngineFov = rawFov;

		currentFovOffset = 0.0f;

		// =====================================================================
		// FOV PUNCH — quick dip-and-overshoot curve.
		// Phase 0→0.35: ramp up (SmoothStep 0→1).
		// Phase 0.35→1: decay back to 0 (SmoothStep 0→1 applied to the tail).
		// =====================================================================
		if (fovPunchStrength > 0.0f) {
			fovPunchTimer += a_delta;
			const float t = fovPunchTimer / std::max(fovPunchDuration, 0.05f);
			if (t >= 1.0f) {
				fovPunchStrength = 0.0f;
				fovPunchValue = 0.0f;
			} else if (t < 0.35f) {
				fovPunchValue = SmoothStep(t / 0.35f);
			} else {
				fovPunchValue = 1.0f - SmoothStep((t - 0.35f) / 0.65f);
			}
		}

		// Punch magnitude is a percentage of the stable base FOV (not of the
		// current worldFOV which already includes our own offset).
		currentFovPunchOffset = baseFov * fovPunchStrength * fovPunchValue;

		// =====================================================================
		// APPLY — set worldFOV from the clean base + offsets.
		// We always update lastAppliedFovOffset to avoid drift when the offset
		// decays below the 0.001 threshold but wasn't yet zeroed.
		// firstPersonFOV (viewmodel/arms FOV) is intentionally left alone.
		// =====================================================================
		const float total = currentFovOffset + currentFovPunchOffset;
		lastAppliedFovOffset = total;

		a_camera->worldFOV = baseFov + total;

		if (a_settings->debugLogging) {
			static float fovLogTimer = 0.0f;
			fovLogTimer += a_delta;
			const bool punchActive = fovPunchStrength > 0.0f;
			if (punchActive || std::abs(total) > 0.1f || fovLogTimer >= 2.0f) {
				logger::info("[FPCameraOverhaul][FOV] base={:.2f} sprint={:.2f} punch={:.2f} total={:.2f} worldFOV={:.2f}",
					baseFov, currentFovOffset, currentFovPunchOffset, total,
					a_camera->worldFOV);
				if (!punchActive && std::abs(total) <= 0.1f) fovLogTimer = 0.0f;
			}
		}
	}

	namespace
	{
		// ---- Crouch-slide detection (FPGunplayOverhaul integration) ----
		// FPGunplayOverhaul's crouch-slide feature adds the runtime keyword
		// "AnimsCrouchSlideKeyword" to the player's TESNPC base form for the
		// duration of the slide (it created the keyword for OAR conditions).
		// We detect the slide the same way OAR does: by editor-ID string match
		// against the NPC's keyword array. HasKeywordString walks the array and
		// compares each keyword's stored formEditorID, so it works even though
		// the keyword is created at runtime and never registered in the global
		// editor-ID map (GetFormByEditorID could miss it depending on plugin
		// load order; the string walk cannot).
		//
		// Both the keyword add/remove (FPGunplayOverhaul) and this check run in
		// the PlayerCharacter::UpdateAnimation hook chain on the same thread,
		// so the array walk cannot race the swap.
		[[nodiscard]] bool IsFPGunplayOverhaulLoaded()
		{
			// All F4SE plugin DLLs are loaded before any gameplay frame runs,
			// so a one-time check is safe here (first call is from Update).
			static const bool loaded = ::GetModuleHandleW(L"FPGunplayOverhaul.dll") != nullptr;
			return loaded;
		}

		[[nodiscard]] bool IsPlayerCrouchSliding(RE::PlayerCharacter* a_player)
		{
			if (!a_player || !IsFPGunplayOverhaulLoaded()) {
				return false;
			}
			auto* npc = a_player->GetNPC();
			return npc && npc->HasKeywordString("AnimsCrouchSlideKeyword");
		}
	}

	void CameraSettleManager::ComputePendingOffset(RE::PlayerCamera* a_camera, float a_delta)
	{
		hasPendingOffset = false;
		pendingPosition = { 0.0f, 0.0f, 0.0f };
		pendingRotation = { 0.0f, 0.0f, 0.0f };
		debugPosition = { 0.0f, 0.0f, 0.0f };
		debugRotation = { 0.0f, 0.0f, 0.0f };

		if (!a_camera || !isInFirstPerson) {
			return;
		}

		auto* settings = Settings::GetSingleton();
		auto* player = RE::PlayerCharacter::GetSingleton();
		const bool weaponDrawn = player && player->currentProcess ? player->GetWeaponMagicDrawn() : false;
		const bool sprinting = player && ((player->moveMode & 0x100) != 0);
		const bool ads = IsADS(a_camera);
		const bool scoped = IsScoped(player, a_camera);

		UpdateFov(a_camera, settings, a_delta, sprinting);

		// Smoothly blend the ADS dampening factor (0 = hip / no dampening, 1 = full ADS dampening).
		// Time-based exponential approach so the response is frame-rate independent and feels
		// natural — when the player aims down sights the camera quickly settles toward focus,
		// and when they un-ADS the natural motion blends back in.
		const float dampenTarget = (settings->adsDampening.enabled && ads) ? 1.0f : 0.0f;
		const float dampenBlendT = std::clamp(a_delta / std::max(settings->adsDampening.blendTime, 0.01f), 0.0f, 1.0f);
		adsDampeningBlend += (dampenTarget - adsDampeningBlend) * dampenBlendT;

		// Per-category effective scale: lerp between 1.0 (no dampening) and the configured
		// per-category scale, weighted by the smoothed adsDampeningBlend. Multiplied by an
		// extra scoped-only factor when the camera is in scope view for sniper-grade stability.
		const auto& d = settings->adsDampening;
		const float scopedExtra = scoped ? d.scopedExtraScale : 1.0f;
		auto categoryScale = [&](float a_catScale) {
			const float target = a_catScale * scopedExtra;
			return 1.0f + (target - 1.0f) * adsDampeningBlend;
		};
		const float kMovement = categoryScale(d.movementScale);
		const float kSneak = categoryScale(d.sneakScale);
		const float kJump = categoryScale(d.jumpScale);
		const float kHit = categoryScale(d.hitScale);
		const float kFire = categoryScale(d.fireScale);
		const float kIdle = categoryScale(d.idleScale);

		// Sum each spring's contribution after applying its category scale. This dampens any
		// in-flight residual oscillation the moment ADS engages, not just newly applied impulses.
		RE::NiPoint3 totalPos = movementSpring.positionOffset * kMovement
			+ jumpSpring.positionOffset * kJump
			+ sneakSpring.positionOffset * kSneak
			+ hitSpring.positionOffset * kHit
			+ fireSpring.positionOffset * kFire
			+ adsSpring.positionOffset;   // not dampened — fires only on the transition edge
		RE::NiPoint3 totalRot = movementSpring.rotationOffset * kMovement
			+ jumpSpring.rotationOffset * kJump
			+ sneakSpring.rotationOffset * kSneak
			+ hitSpring.rotationOffset * kHit
			+ fireSpring.rotationOffset * kFire
			+ adsSpring.rotationOffset;   // not dampened — fires only on the transition edge

		const bool idleEnabled = weaponDrawn ? settings->idleNoiseEnabledDrawn : settings->idleNoiseEnabledHolstered;
		const bool moving = currentMovementAction != ActionType::kTotal || sprinting || IsInAir(player);
		const float targetIdle = idleEnabled && !moving ? 1.0f : 0.0f;
		const float idleStep = std::clamp(a_delta / std::max(settings->idleNoiseBlendTime, 0.01f), 0.0f, 1.0f);
		idleNoiseAmplitude += (targetIdle - idleNoiseAmplitude) * idleStep;
		idleNoisePhase += a_delta * (weaponDrawn ? settings->idleNoiseFrequencyDrawn : settings->idleNoiseFrequencyHolstered) * PI * 2.0f;

		if (idleNoiseAmplitude > 0.001f) {
			const float s1 = std::sin(idleNoisePhase);
			const float s2 = std::sin(idleNoisePhase * 0.61f + 1.7f);
			const float posX = weaponDrawn ? settings->idleNoisePosAmpXDrawn : settings->idleNoisePosAmpXHolstered;
			const float posY = weaponDrawn ? settings->idleNoisePosAmpYDrawn : settings->idleNoisePosAmpYHolstered;
			const float posZ = weaponDrawn ? settings->idleNoisePosAmpZDrawn : settings->idleNoisePosAmpZHolstered;
			const float rotX = weaponDrawn ? settings->idleNoiseRotAmpXDrawn : settings->idleNoiseRotAmpXHolstered;
			const float rotY = weaponDrawn ? settings->idleNoiseRotAmpYDrawn : settings->idleNoiseRotAmpYHolstered;
			const float rotZ = weaponDrawn ? settings->idleNoiseRotAmpZDrawn : settings->idleNoiseRotAmpZHolstered;

			const float idleAmp = idleNoiseAmplitude * kIdle;
			totalPos = totalPos + RE::NiPoint3{ s2 * posX, s1 * posY, s1 * posZ } * idleAmp;
			totalRot = totalRot + RE::NiPoint3{ s1 * rotX * DEG_TO_RAD, s2 * rotY * DEG_TO_RAD, s2 * rotZ * DEG_TO_RAD } * idleAmp;
		}

		// ---- Crouch-slide camera shake (FPGunplayOverhaul integration) ----
		// A continuous rumble while the player is sliding, with a smooth
		// exponential blend in on slide start and out on slide end. Three
		// detuned sine waves (irrational-ish frequency ratios) keep the motion
		// from settling into a visible repeating loop, same trick as the idle
		// noise above but faster and stronger.
		{
			const auto& css = settings->crouchSlideShake;
			const bool sliding = css.enabled && IsPlayerCrouchSliding(player);
			if (sliding != wasSliding) {
				wasSliding = sliding;
				if (settings->debugLogging) {
					logger::info("[FPCameraOverhaul][Slide] Crouch slide {} (keyword {})",
						sliding ? "START" : "END", sliding ? "present" : "gone");
				}
			}
			const float slideTarget = sliding ? 1.0f : 0.0f;
			const float slideBlendTime = sliding ? css.blendInTime : css.blendOutTime;
			const float slideStep = std::clamp(a_delta / std::max(slideBlendTime, 0.01f), 0.0f, 1.0f);
			slideShakeBlend += (slideTarget - slideShakeBlend) * slideStep;

			if (slideShakeBlend > 0.001f) {
				slideShakePhase += a_delta * css.frequency * PI * 2.0f;
				const float s1 = std::sin(slideShakePhase);
				const float s2 = std::sin(slideShakePhase * 1.31f + 0.9f);
				const float s3 = std::sin(slideShakePhase * 0.77f + 2.1f);
				const float amp = slideShakeBlend * css.intensity;

				// Mostly vertical/lateral positional judder (no forward pumping,
				// which reads as stutter), and wobble on all three rotation axes
				// with pitch dominant — matches the feel of scraping along the
				// ground. Rotation components use the same axis convention as
				// the impulses (x = pitch slot, y = roll slot, z = yaw slot in
				// ApplyToFPSkeleton's remap).
				totalPos = totalPos + RE::NiPoint3{
					s2 * css.posAmplitude,
					0.0f,
					s1 * css.posAmplitude } * amp;
				totalRot = totalRot + RE::NiPoint3{
					s1 * css.rotAmplitude * DEG_TO_RAD,
					s3 * css.rotAmplitude * 0.6f * DEG_TO_RAD,
					s2 * css.rotAmplitude * 0.8f * DEG_TO_RAD } * amp;
			} else {
				// Fully faded out: rewind the phase so every slide starts at the
				// same (zero-offset) point of the waveform instead of popping in
				// mid-swing.
				slideShakePhase = 0.0f;
			}
		}

		// ---- Landing shake ----
		// Decaying rattle fired on touchdown and scaled by fall height (see
		// StartLandingShake). Runs after the springs so it layers on top of the
		// Land impulse rather than replacing it, and carries its own ADS/scoped/
		// sneak scaling instead of going through the ADS dampening categories --
		// a hard landing should still register when aiming, just less.
		UpdateLandingShake(a_delta, totalPos, totalRot, ads, scoped, wasSneaking);

		// ---- Procedural ADS transition envelope ----
		if (adsTransitionActive) {
			adsTransitionTimer += a_delta;
			adsTransitionProgress = std::clamp(adsTransitionTimer / std::max(adsTransitionDuration, 0.001f), 0.0f, 1.0f);

			const ADSTransitionCurveSettings& tcfg = adsTransitionIsEnter ? settings->adsEnterCurve : settings->adsExitCurve;
			const float env = EvaluateTransitionEnvelope(tcfg, adsTransitionProgress) * settings->globalIntensity;

			totalPos = totalPos + RE::NiPoint3{
				tcfg.peakOffsetX * env,
				tcfg.peakOffsetY * env,
				tcfg.peakOffsetZ * env
			};
			totalRot = totalRot + RE::NiPoint3{
				-tcfg.peakRotPitch * env * DEG_TO_RAD,  // negated to match impulse pitch convention
				tcfg.peakRotRoll  * env * DEG_TO_RAD,
				tcfg.peakRotYaw   * env * DEG_TO_RAD
			};

			if (adsTransitionProgress >= 1.0f) {
				adsTransitionActive = false;
				if (settings->debugLogging)
					logger::info("[FPCameraOverhaul][ADS] {} curve complete", adsTransitionIsEnter ? "Enter" : "Exit");
			}
		}

		totalPos = ClampVector(totalPos, 35.0f);
		totalRot = ClampVector(totalRot, 20.0f * DEG_TO_RAD);

		pendingPosition = totalPos;
		pendingRotation = totalRot;
		debugPosition = totalPos;
		debugRotation = totalRot;
		hasPendingOffset = (std::abs(totalPos.x) + std::abs(totalPos.y) + std::abs(totalPos.z) +
								std::abs(totalRot.x) + std::abs(totalRot.y) + std::abs(totalRot.z)) > 0.0f;

		cameraTelemetryLogTimer += a_delta;
	}

	namespace
	{
		// Pivot bone to insert above. We exclusively target the "Camera" bone in the
		// FP skeleton — that's the bone the engine uses to derive the camera viewpoint.
		// Inserting above "Camera" moves only the camera; arms and the weapon (children
		// of Chest/Spine2) stay put. Inserting higher up (e.g. above Spine2) moves the
		// arms and weapon too, which causes severe viewmodel glitching.
		// This is the same pattern UneducatedShooter uses for its lean feature
		// (CameraInserted1st above Camera).
		constexpr const char* kFPCameraOverhaulInsertedBoneName = "FPCameraOverhaul_CameraInserted1st";
		constexpr const char* kPivotBoneName = "Camera";
	}

	RE::NiNode* CameraSettleManager::FindOrInsertCameraPivot(RE::PlayerCharacter* a_player)
	{
		if (!a_player) {
			return nullptr;
		}

		// player->Get3D(true) returns the first-person 3D root node
		auto* fp3D = a_player->Get3D(true);
		if (!fp3D) {
			return nullptr;
		}
		auto* fpRoot = fp3D->IsNode();
		if (!fpRoot) {
			return nullptr;
		}

		// Invalidate cached pointers if the FP skeleton was rebuilt (e.g. after equip).
		const auto fpRootRefId = reinterpret_cast<std::uintptr_t>(fpRoot) & 0xFFFFFFFFu;
		if (cachedFpRootRefId != fpRootRefId) {
			cachedTargetNode = nullptr;
			cachedInsertedBone = nullptr;
			cachedFpRootRefId = static_cast<std::uint32_t>(fpRootRefId);
			hasLoggedSkeleton = false;
		}

	// Validate cached inserted bone — must still be findable under fpRoot.
	if (cachedInsertedBone) {
		const RE::BSFixedString insertedName{ kFPCameraOverhaulInsertedBoneName };
		if (fpRoot->GetObjectByName(insertedName) == cachedInsertedBone.get()) {
			return cachedInsertedBone.get();
		}
			cachedInsertedBone = nullptr;
			cachedTargetNode = nullptr;
		}

		// Locate the "Camera" bone in the FP skeleton — exclusively. We do NOT fall back
		// to Spine2/Chest/COM, because those parent the arms and weapon meshes; modifying
		// them would visibly distort the viewmodel. The Camera bone parents only the
		// camera viewpoint.
		const RE::BSFixedString pivotName{ kPivotBoneName };
		RE::NiNode* pivotBone = nullptr;
		if (auto* obj = fpRoot->GetObjectByName(pivotName)) {
			pivotBone = obj->IsNode();
		}

		if (!pivotBone) {
			if (!hasLoggedSkeleton) {
				logger::warn("[FPCameraOverhaul] '{}' bone not found in FP skeleton (root='{}')",
					kPivotBoneName,
					fpRoot->name.c_str() ? fpRoot->name.c_str() : "?");
				hasLoggedSkeleton = true;
			}
			return nullptr;
		}
		const char* foundName = kPivotBoneName;

	// Reuse an existing inserted bone if one is already in place (e.g. after a reload).
	const RE::BSFixedString insertedName{ kFPCameraOverhaulInsertedBoneName };
	if (auto* existing = fpRoot->GetObjectByName(insertedName)) {
		if (auto* existingNode = existing->IsNode()) {
			if (existingNode->GetObjectByName(pivotBone->name)) {
				cachedTargetNode = pivotBone;
				cachedInsertedBone = existingNode;
				cachedPivotName = foundName;
				return existingNode;
			}
			// Structure mismatch: detach the stale node before reinserting so it
			// doesn't remain as an orphan with no children in the skeleton.
			logger::warn("[FPCameraOverhaul] Inserted bone structure mismatch, reinserting");
			if (auto* staleParent = existingNode->parent) {
				staleParent->DetachChild(existingNode);
			}
		}
	}

	// Insert a new NiNode between pivotBone and its parent:
	//   Before: parent -> pivotBone
	//   After:  parent -> inserted -> pivotBone
	//
	// Safe insertion: pre-detach pivotBone via the NiPointer overload to keep it
	// alive (refcount >= 1) while its slot in parent's array is freed. This lets
	// AttachChild(inserted) reuse that freed slot without growing the array, and
	// clears pivotBone->parent so the subsequent AttachChild(pivotBone) won't
	// trigger an implicit DetachFromParent that would drop refcount to 0 and free
	// the bone mid-insertion (IncRefCount use-after-free crash).
	auto* inserted = new RE::NiNode(1);
	if (!inserted) {
		return nullptr;
	}
	inserted->name = insertedName;
	inserted->local.translate = RE::NiPoint3{ 0.0f, 0.0f, 0.0f };
	inserted->local.rotate.MakeIdentity();

	RE::NiNode* parent = pivotBone->parent;
	if (parent) {
		RE::NiPointer<RE::NiAVObject> pivotRef;
		parent->DetachChild(pivotBone, pivotRef);  // detach + keep alive via pivotRef
		pivotBone->parent = nullptr;               // prevent double-detach in AttachChild
		parent->AttachChild(inserted, true);       // reuses freed slot; no reallocation
		inserted->parent = parent;
	}
	// pivotBone->parent is null; AttachChild skips the implicit DetachFromParent
	inserted->AttachChild(pivotBone, true);

		cachedTargetNode = pivotBone;
		cachedInsertedBone = inserted;
		cachedPivotName = foundName;

		logger::info("[FPCameraOverhaul] Inserted bone '{}' above '{}' in FP skeleton",
			kFPCameraOverhaulInsertedBoneName, foundName);

		return inserted;
	}

	void CameraSettleManager::ApplyToFPSkeleton()
	{
		if (!isInFirstPerson) {
			return;
		}

		auto* player = RE::PlayerCharacter::GetSingleton();
		if (!player) {
			return;
		}

		auto* inserted = FindOrInsertCameraPivot(player);
		if (!inserted) {
			return;
		}

		cameraNodePositionBefore = inserted->local.translate;
		cameraNodeRotationBefore = MatrixToEulerDegrees(inserted->local.rotate);

		if (hasPendingOffset) {
			// =====================================================================
			// Axis behaviour at the inserted node above the FP "Camera" bone is
			// not consistent between TRANSLATION and ROTATION (rotation is
			// composed by walking up the parent chain through the existing
			// camera/skeleton transforms, which apparently arrives at a frame
			// that's tilted relative to the bone-local translate frame).
			//
			// EMPIRICAL CONVENTIONS (do NOT touch without re-testing in-game):
			//
			// TRANSLATION — straight-through. User reports:
			//     fImpulseX (lateral)  → camera moves left/right  ✓
			//     fImpulseY (forward)  → camera moves forward/back ✓
			//     fImpulseZ (vertical) → camera moves up/down      ✓
			//
			// ROTATION — remapped (verified by the user as "much better", no
			// pendulum, axes match the slider labels):
			//     fRotImpulseX (Pitch) → fed into a_roll  arg
			//     fRotImpulseY (Roll)  → fed into a_yaw   arg
			//     fRotImpulseZ (Yaw)   → fed into a_pitch arg
			//
			// EulerToMatrix(a_pitch, a_roll, a_yaw) builds R = Rx·Ry·Rz so the
			// bone-local axis chosen by each named arg is:
			//     a_pitch → Rx slot
			//     a_yaw   → Ry slot
			//     a_roll  → Rz slot
			// =====================================================================
			const RE::NiMatrix3 R = EulerToMatrix(
			/*a_pitch=*/-pendingRotation.x,  // user pitch → Rx slot (negated: + = up)
			/*a_roll=*/pendingRotation.z,    // user yaw   → Rz slot
			/*a_yaw=*/pendingRotation.y);    // user roll  → Ry slot

			// Position is straight-through: user X/Y/Z map 1:1 to bone X/Y/Z.
			const RE::NiPoint3 fpPosOffset{
				pendingPosition.x,  // user lateral  → bone X
				pendingPosition.y,  // user forward  → bone Y
				pendingPosition.z   // user vertical → bone Z
			};

			// =====================================================================
			// Rotate-IN-PLACE pivot.
			// The Camera bone's local.translate (relative to the newly inserted
			// node, which sits where Camera's old parent did) is its position in
			// the inserted node's local frame. Rotating the inserted node by R
			// would normally swing the Camera bone in an arc of radius |q| around
			// the inserted node's origin. To make the rotation pivot AT q (i.e.
			// at the Camera bone's own world position), we offset the inserted
			// node by   T = q − R^T·q   so that after rotation the Camera bone
			// world position is unchanged.
			//
			// We deliberately do NOT use PlayerCamera::cameraRoot->world.translate
			// as the pivot. That node is engine-managed and updates AFTER our
			// hook each frame; using it would create a 1-frame feedback loop
			// (this frame's pivot reads last frame's modification), which causes
			// drift and pendulum behaviour exactly like the user described.
			// =====================================================================
			const RE::NiPoint3 q = cachedTargetNode ? cachedTargetNode->local.translate : RE::NiPoint3{ 0.0f, 0.0f, 0.0f };

			// =====================================================================
			// IMPORTANT — NiMatrix3 convention.
			// In NetImmerse / Gamebryo (which F4 inherits) NiMatrix3 stores its
			// rotation with ROWS being the local-frame basis axes expressed in
			// PARENT coords. To transform a vector v from local-frame to
			// parent-frame the engine uses M^T * v, NOT M * v. UneducatedShooter's
			// lean code (the user-cited reference) confirms this: it computes
			// `inserted->local.translate = targetCamPos - Transpose(rot) * camLocal`
			// to keep the camera anchored. Using `R * q` here (the previous
			// formula) over-rotated the pivot and is exactly what produced the
			// "leaning around a distant point" behaviour the user reported.
			// =====================================================================
			const RE::NiMatrix3 Rt = Transpose(R);
			const RE::NiPoint3 rotatedQ = MatMulPoint(Rt, q);
			inserted->local.translate.x = q.x + fpPosOffset.x - rotatedQ.x;
			inserted->local.translate.y = q.y + fpPosOffset.y - rotatedQ.y;
			inserted->local.translate.z = q.z + fpPosOffset.z - rotatedQ.z;
			inserted->local.rotate = R;
		} else {
			inserted->local.translate = RE::NiPoint3{ 0.0f, 0.0f, 0.0f };
			inserted->local.rotate.MakeIdentity();
		}

		cameraNodePositionAfter = inserted->local.translate;
		cameraNodeRotationAfter = MatrixToEulerDegrees(inserted->local.rotate);

		auto* settings = Settings::GetSingleton();
		if (settings->debugLogging && cameraTelemetryLogTimer >= 0.5f) {
			cameraTelemetryLogTimer = 0.0f;
			const RE::NiPoint3 pivotLocal = cachedTargetNode ? cachedTargetNode->local.translate : RE::NiPoint3{};
			logger::info(
				"[FPCameraOverhaul] FPSkel inserted='{}' pivot='{}' pivotLocal=({:.3f},{:.3f},{:.3f}) "
				"userPos=({:.4f},{:.4f},{:.4f}) userRotDeg=({:.3f},{:.3f},{:.3f}) "
				"finalLocalPos=({:.4f},{:.4f},{:.4f}) finalLocalRotDeg=({:.3f},{:.3f},{:.3f})",
				kFPCameraOverhaulInsertedBoneName,
				cachedPivotName ? cachedPivotName : "?",
				pivotLocal.x, pivotLocal.y, pivotLocal.z,
				debugPosition.x, debugPosition.y, debugPosition.z,
				debugRotation.x, debugRotation.y, debugRotation.z,
				cameraNodePositionAfter.x, cameraNodePositionAfter.y, cameraNodePositionAfter.z,
				cameraNodeRotationAfter.x, cameraNodeRotationAfter.y, cameraNodeRotationAfter.z);
		}
	}

	void CameraSettleManager::Update(float a_delta)
	{
		auto* settings = Settings::GetSingleton();
		if (!settings->enabled) {
			Reset();
			return;
		}

		settings->CheckForReload(a_delta);

		auto* camera = RE::PlayerCamera::GetSingleton();
		auto* player = RE::PlayerCharacter::GetSingleton();
		if (!camera || !player) {
			return;
		}

		if (IsGamePaused()) {
			if (settings->resetOnPause) {
				Reset();
			}
			return;
		}

		const bool vatsHold = IsVATSCamera(camera) || IsVATSMenuOpen();
		if (vatsHold) {
			if (!vatsSuppressionActive) {
				if (settings->debugLogging) {
					logger::info("[FPCameraOverhaul] VATS — suspending camera/FOV/vignette until exit");
				}
				Reset();
				vatsSuppressionActive = true;
			}
			// Keep internal FP latch false so exiting VATS triggers the same
			// re-init path as returning from third-person (base FOV re-capture, etc.).
			isInFirstPerson = false;
			return;
		}
		vatsSuppressionActive = false;

		const bool nowFirstPerson = IsFirstPerson(camera);
		if (nowFirstPerson != isInFirstPerson) {
			logger::info("[FPCameraOverhaul] First-person state changed: {} -> {}", isInFirstPerson, nowFirstPerson);
			Reset();
			isInFirstPerson = nowFirstPerson;
			if (isInFirstPerson) {
				RegisterAnimEventSink();
			}
		}

		if (!isInFirstPerson) {
			return;
		}

		DetectActions(player, a_delta);

		UpdateBlend(movementSpring, movementBlend, a_delta);
		UpdateBlend(jumpSpring, jumpBlend, a_delta);
		UpdateBlend(sneakSpring, sneakBlend, a_delta);
		UpdateBlend(hitSpring, hitBlend, a_delta);
		UpdateBlend(fireSpring, fireBlend, a_delta);
		UpdateBlend(adsSpring, adsBlend, a_delta);

		const bool weaponDrawn = player->currentProcess ? player->GetWeaponMagicDrawn() : false;
		const auto common = settings->GetActionSettings(ActionType::WalkForward, weaponDrawn);
		UpdateSpring(movementSpring, currentMovementAction != ActionType::kTotal ? settings->GetActionSettings(currentMovementAction, weaponDrawn) : common, a_delta, settings);
		UpdateSpring(jumpSpring, settings->GetActionSettings(ActionType::Jump, weaponDrawn), a_delta, settings);
		UpdateSpring(sneakSpring, settings->GetActionSettings(ActionType::Sneak, weaponDrawn), a_delta, settings);
		UpdateSpring(hitSpring, settings->GetActionSettings(ActionType::TakingHit, weaponDrawn), a_delta, settings);
		UpdateSpring(fireSpring, settings->GetActionSettings(ActionType::FireSemi, weaponDrawn), a_delta, settings);
		UpdateSpring(adsSpring, settings->GetActionSettings(ActionType::ADSEnter, weaponDrawn), a_delta, settings);

		ComputePendingOffset(camera, a_delta);
		ApplyToFPSkeleton();

		// Update vignette effect (uses sneak/ADS state from DetectActions)
		UpdateVignette(a_delta, wasSneaking, lastADS);
	}

	void CameraSettleManager::UpdateVignette(float a_delta, bool a_sneaking, bool a_ads)
	{
		auto* settings = Settings::GetSingleton();
		const auto& vig = settings->vignette;

		const bool anyVignetteChannel =
			vig.enabled && (vig.sneakEnabled || vig.adsEnabled);
		constexpr float kIdleEps = 0.001f;

		// Perf: when the vignette cannot display and nothing is still fading out,
		// keep the published render alpha at zero and bail. The HUD callback then
		// draws nothing.
		if (!anyVignetteChannel && vignetteCurrentStrength <= kIdleEps) {
			vignetteCurrentStrength = 0.0f;
			vignetteTargetStrength = 0.0f;
			vignetteReleaseGrace = 0.0f;
			vignetteHeldTarget = 0.0f;
			vignetteRenderStrength.store(0.0f, std::memory_order_relaxed);
			return;
		}

		// Single texture overlay: the baked alpha already reaches fully-opaque
		// black at the screen edges, so the effect saturates at strength 1.0.
		// The old stacked-Scaleform scheme let intensity exceed 1.0 by layering
		// several movies; one texture can't darken past opaque, so cap here.
		constexpr float maxStrength = 1.0f;

		// Raw target straight from the current ADS/sneak state this frame.
		float rawTarget = 0.0f;
		if (vig.enabled) {
			if (a_sneaking && vig.sneakEnabled)
				rawTarget = std::max(rawTarget, vig.sneakIntensity);
			if (a_ads && vig.adsEnabled)
				rawTarget = std::max(rawTarget, vig.adsIntensity);
		}

		// Release grace. While the raw signal is engaged we hold its value and
		// re-arm the grace window. When the raw signal drops we keep feeding the
		// last engaged value until the window elapses, so a brief (1-2 frame)
		// detection dropout in IsADS / the sneak latch cannot momentarily zero
		// the target and collapse the overlay (which would look like a flicker).
		// Kept short so a genuine ADS/sneak release starts fading out almost
		// immediately (then eases over blendOutTime) rather than lingering: this
		// only needs to outlast a couple of dropped detection frames.
		constexpr float kVignetteReleaseGraceSeconds = 0.05f;
		float target = rawTarget;
		if (rawTarget > 0.0f) {
			vignetteReleaseGrace = kVignetteReleaseGraceSeconds;
			vignetteHeldTarget = rawTarget;
		} else if (vignetteReleaseGrace > 0.0f) {
			vignetteReleaseGrace = std::max(0.0f, vignetteReleaseGrace - a_delta);
			target = vignetteHeldTarget;
		}

		vignetteTargetStrength = std::clamp(target, 0.0f, maxStrength);

		// Decisive state probe (debug-only, rate-limited). This is the single
		// clean line that replaces the earlier scattered vignette diagnostics.
		// It reveals whether the overlay actually HOLDS during a sustained aim
		// / crouch, or oscillates -- and if it oscillates, which raw input is
		// dropping (gunState / camera state feed IsADS; a_sneaking is the anim
		// latch). Enable "Debug Logging" in the menu, hold ADS steady ~5 s,
		// then crouch steady ~5 s, and read this stream.
		if (settings->debugLogging) {
			vignetteTelemetryTimer += a_delta;
			if ((rawTarget > 0.0f || vignetteCurrentStrength > kIdleEps) &&
				vignetteTelemetryTimer >= 0.5f) {
				vignetteTelemetryTimer = 0.0f;
				auto* dbgPlayer = RE::PlayerCharacter::GetSingleton();
				auto* dbgCam = RE::PlayerCamera::GetSingleton();
				const std::uint32_t gunState = dbgPlayer ? static_cast<std::uint32_t>(dbgPlayer->gunState) : 99u;
				const std::uint32_t camState = (dbgCam && dbgCam->currentState)
					? static_cast<std::uint32_t>(dbgCam->currentState->id.underlying()) : 99u;
				logger::info("[FPCameraOverhaul][Vignette] probe: rawTarget={:.2f} target={:.2f} "
					"strength={:.3f} ads={} sneaking={} gunState={} camState={} grace={:.2f}",
					rawTarget, target, vignetteCurrentStrength,
					a_ads, a_sneaking, gunState, camState, vignetteReleaseGrace);
			}
		}

		if (vignetteCurrentStrength < vignetteTargetStrength) {
			const float rate = vig.blendInTime > 0.01f ? a_delta / vig.blendInTime : 1.0f;
			vignetteCurrentStrength = std::min(vignetteCurrentStrength + rate, vignetteTargetStrength);
		} else if (vignetteCurrentStrength > vignetteTargetStrength) {
			const float rate = vig.blendOutTime > 0.01f ? a_delta / vig.blendOutTime : 1.0f;
			vignetteCurrentStrength = std::max(vignetteCurrentStrength - rate, vignetteTargetStrength);
		}

		constexpr float kEpsilon = 0.001f;
		if (vignetteCurrentStrength <= kEpsilon) {
			vignetteCurrentStrength = 0.0f;
		}

		// Publish the blended strength (0..1) for the render-thread HUD callback
		// in Menu.cpp, which uses it as the draw alpha for the vignette texture.
		// This is the ONLY hand-off to rendering now; there is no Scaleform menu,
		// no SetVariable, and no per-layer show/hide.
		vignetteRenderStrength.store(std::clamp(vignetteCurrentStrength, 0.0f, 1.0f), std::memory_order_relaxed);
	}

	void CameraSettleManager::Reset()
	{
		if (auto* camera = RE::PlayerCamera::GetSingleton()) {
			if (std::abs(lastAppliedFovOffset) > 0.001f) {
				camera->worldFOV -= lastAppliedFovOffset;
			}
		}

		movementSpring.Reset();
		jumpSpring.Reset();
		sneakSpring.Reset();
		hitSpring.Reset();
		fireSpring.Reset();
		adsSpring.Reset();
		adsTransitionActive   = false;
		adsTransitionTimer    = 0.0f;
		adsTransitionProgress = 0.0f;
		adsTransitionDuration = 0.0f;
		movementBlend.Reset();
		jumpBlend.Reset();
		sneakBlend.Reset();
		hitBlend.Reset();
		fireBlend.Reset();
		adsBlend.Reset();
		currentMovementAction = ActionType::kTotal;
		lastMovementAction = ActionType::kTotal;
		wasWeaponDrawn = false;
		wasSprinting = false;
		wasSneaking = false;
		wasInAir = false;
		wasFiring = false;
		wasAutoFiring = false;
		needsAutoStop = false;
		airTime = 0.0f;
		landingCooldown = 0.0f;
		fallPeakZ = 0.0f;
		fallTracking = false;
		lastFallHeight = 0.0f;
		lastFallAirTime = 0.0f;
		landingShakeTimer = 0.0f;
		landingShakeDuration = 0.0f;
		landingShakeStrength = 0.0f;
		landingShakeEnvelope = 0.0f;
		landingShakePhase = 0.0f;
		landingShakePhaseOffset = 0.0f;
		landingShakeJitter.fill(1.0f);
		fireCooldown = 0.0f;
		autoLoopTimer = 0.0f;
		sustainedFireTime = 0.0f;
		autoStopTimer = 0.0f;
		hitCooldown = 0.0f;
		idleNoiseAmplitude = 0.0f;
		slideShakeBlend = 0.0f;
		slideShakePhase = 0.0f;
		wasSliding = false;
		fovPunchStrength = 0.0f;
		fovPunchValue = 0.0f;
		currentFovOffset = 0.0f;
		currentFovPunchOffset = 0.0f;
		lastAppliedFovOffset = 0.0f;
		baseFov = 0.0f;
		lastEngineFov = 0.0f;
		baseFovReady = false;
		cameraTelemetryLogTimer = 0.0f;
		adsDampeningBlend = 0.0f;
		stateLogTimer = 0.0f;
		lastStanceValue = 0xFFu;
		lastLoggedGunState = 0xFFu;
		// Don't clear sneakAnimEventsSeen: it's a "have we ever seen one in
		// this session" latch used to decide whether to fall back to
		// forceSneak polling. Resetting it on every state change would
		// repeatedly trip the wrong fallback path.

		// Vignette: clear strength and publish zero so the ImGui HUD callback
		// draws nothing. (No Scaleform menus to hide anymore.)
		vignetteCurrentStrength = 0.0f;
		vignetteTargetStrength = 0.0f;
		vignetteReleaseGrace = 0.0f;
		vignetteHeldTarget = 0.0f;
		vignetteTelemetryTimer = 0.0f;
		vignetteRenderStrength.store(0.0f, std::memory_order_relaxed);

		hasPendingOffset = false;
		pendingPosition = { 0.0f, 0.0f, 0.0f };
		pendingRotation = { 0.0f, 0.0f, 0.0f };
		debugPosition = { 0.0f, 0.0f, 0.0f };
		debugRotation = { 0.0f, 0.0f, 0.0f };
		cameraNodePositionBefore = { 0.0f, 0.0f, 0.0f };
		cameraNodeRotationBefore = { 0.0f, 0.0f, 0.0f };
		cameraNodePositionAfter = { 0.0f, 0.0f, 0.0f };
		cameraNodeRotationAfter = { 0.0f, 0.0f, 0.0f };

	// Clear the inserted bone's transform so the FP skeleton returns to its default
	// pose; we deliberately do not detach it because the engine may be holding
	// pointers, and the bone is harmless when zeroed. This write is memory-safe
	// even if the engine has torn down the FP skeleton since our last frame:
	// cachedInsertedBone is a refcounted NiPointer, so the node it targets is
	// kept alive by us (writing to an orphaned node is a no-op visually).
	// Previously this was a raw pointer and this exact write was a use-after-free
	// heap stomp after skeleton rebuilds — the cause of random Havok blend CTDs.
	if (cachedInsertedBone) {
		cachedInsertedBone->local.translate = RE::NiPoint3{ 0.0f, 0.0f, 0.0f };
		cachedInsertedBone->local.rotate.MakeIdentity();
	}
	// Don't null cachedInsertedBone here — we want to keep reusing it across frames.
	// It's only invalidated when the FP skeleton itself is rebuilt (handled in
	// FindOrInsertCameraPivot).
	}

	void CameraSettleManager::FillDebugSnapshot(DebugSnapshot& a_snapshot) const
	{
		auto* settings = Settings::GetSingleton();
		a_snapshot.enabled = settings->enabled;
		a_snapshot.inFirstPerson = isInFirstPerson;
		a_snapshot.weaponDrawn = wasWeaponDrawn;
		a_snapshot.ads = lastADS;
		a_snapshot.scoped = lastScoped;
		a_snapshot.sprinting = wasSprinting;
		a_snapshot.inAir = wasInAir;
		a_snapshot.firing = wasFiring;
		a_snapshot.automatic = lastWeaponAutomatic;
		a_snapshot.sustainedFireSeconds = sustainedFireTime;
		a_snapshot.fovOffset = lastAppliedFovOffset;
		a_snapshot.lastFallHeight = lastFallHeight;
		a_snapshot.lastFallAirTime = lastFallAirTime;
		a_snapshot.landingShakeStrength = landingShakeStrength;
		a_snapshot.landingShakeEnvelope = landingShakeEnvelope;
		a_snapshot.positionOffset = debugPosition;
		a_snapshot.rotationOffset = debugRotation;
		a_snapshot.cameraNodePositionBefore = cameraNodePositionBefore;
		a_snapshot.cameraNodeRotationBefore = cameraNodeRotationBefore;
		a_snapshot.cameraNodePositionAfter = cameraNodePositionAfter;
		a_snapshot.cameraNodeRotationAfter = cameraNodeRotationAfter;
	}

	namespace
	{
		// Global time multiplier set by the `sgtm` console command.
		// CommonLib supplies the correct relocation for OG / NG / AE.
		float GetGlobalTimeMult()
		{
			float v = RE::BSTimer::QGlobalTimeMultiplier();
			if (v <= 0.0f || v > 100.0f) v = 1.0f;
			return v;
		}

		std::atomic<int> g_updateHookCallCount{ 0 };

		// PlayerCharacter::UpdateAnimation is vtable slot 0x9F on OG, NG,
		// and AE. Replaces the old unpublished RunActorUpdates+0x17 call-site
		// hook so one DLL works across all three Address Library databases.
		struct PlayerUpdateAnimationHook
		{
			static void Thunk(RE::PlayerCharacter* a_player, float a_delta)
			{
				Original(a_player, a_delta);

				static auto lastClock = std::chrono::high_resolution_clock::now();
				const auto now = std::chrono::high_resolution_clock::now();
				float realDelta = std::chrono::duration<float>(now - lastClock).count();
				lastClock = now;
				realDelta = std::clamp(realDelta, 0.0001f, 0.1f);

				const float gameDelta = realDelta * GetGlobalTimeMult();

				const int callCount = g_updateHookCallCount.fetch_add(1, std::memory_order_relaxed) + 1;
				if (callCount <= 5 || callCount % 600 == 0) {
					logger::info("[FPCameraOverhaul] UpdateAnimation hook fired (call #{}, realDt={:.4f}, gameDt={:.4f}, sgtm={:.4f})",
						callCount, realDelta, gameDelta, GetGlobalTimeMult());
				}

				CameraSettleManager::GetSingleton()->Update(gameDelta);
			}

			static void Install()
			{
				REL::Relocation<std::uintptr_t> vtable{ RE::VTABLE::PlayerCharacter[0] };
				Original = vtable.write_vfunc(0x9F, Thunk);
			}

			inline static REL::Relocation<decltype(Thunk)> Original;
		};
	}

	void Install()
	{
		PlayerUpdateAnimationHook::Install();

		auto* mgr = CameraSettleManager::GetSingleton();
		mgr->RegisterAnimEventSink();
		mgr->RegisterHitEventSink();

		const float initSgtm = GetGlobalTimeMult();
		logger::info("[FPCameraOverhaul] Hooks installed: PlayerCharacter::UpdateAnimation vfunc 0x9F "
			"(FP-skeleton bone insertion mode)  sgtm={:.4f}", initSgtm);
	}
}
