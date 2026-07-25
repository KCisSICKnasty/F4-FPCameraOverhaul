#pragma once

#include "PCH.h"

namespace CameraSettle
{
	// Minimal declarations for ImageSpaceModifier runtime control.
	// Derived from CommonLibF4PreNG's ImageSpaceModifier.h — only the
	// types and statics needed to Trigger / Stop / set strength.

	class ImageSpaceModifierInstanceForm;

	class ImageSpaceModifierInstance : public RE::NiObject
	{
	public:
		static constexpr auto RTTI{ RE::RTTI::ImageSpaceModifierInstance };
		static constexpr auto VTABLE{ RE::VTABLE::ImageSpaceModifierInstance };

		virtual ~ImageSpaceModifierInstance() = default;

		virtual bool IsExpired();
		virtual void Apply() = 0;
		virtual void PrintInfo(char* a_buffer) = 0;
		virtual ImageSpaceModifierInstanceForm* IsForm();

		float strength;                       // 10
		RE::NiPointer<RE::NiAVObject> target; // 18
		float age;                            // 20
		std::uint32_t flags;                  // 24
	};
	static_assert(sizeof(ImageSpaceModifierInstance) == 0x28);

	class ImageSpaceModifierInstanceForm : public ImageSpaceModifierInstance
	{
	public:
		static constexpr auto RTTI{ RE::RTTI::ImageSpaceModifierInstanceForm };
		static constexpr auto VTABLE{ RE::VTABLE::ImageSpaceModifierInstanceForm };

		virtual ~ImageSpaceModifierInstanceForm() = default;

		virtual bool IsExpired() override;
		virtual void Apply() override;
		virtual void PrintInfo(char* a_buffer) override;
		virtual ImageSpaceModifierInstanceForm* IsForm() override;

		static ImageSpaceModifierInstanceForm* Trigger(const RE::BSFixedString& a_name)
		{
			using func_t = decltype(&ImageSpaceModifierInstanceForm::Trigger);
			REL::Relocation<func_t> func{ REL::ID(1216312) };
			return func(a_name);
		}

		static void Stop(const RE::BSFixedString& a_name)
		{
			using func_t = decltype(&ImageSpaceModifierInstanceForm::Stop);
			REL::Relocation<func_t> func{ REL::ID(549773) };
			return func(a_name);
		}

		RE::TESImageSpaceModifier* imageSpaceMod;     // 28
		RE::TESImageSpaceModifier* lastImageSpaceMod; // 30
		float lastStrength;                            // 38
		RE::NiPointer<RE::NiAVObject> lastTarget;     // 40
		float transitionTime;                          // 48
	};
	static_assert(sizeof(ImageSpaceModifierInstanceForm) == 0x50);
}
