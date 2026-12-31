// SPDX-License-Identifier: GPL-3.0-only
// NoUnderwaterReading: the player cannot read books or notes while swimming,
// in the air, in combat or in the dark.
#include "FindCalls.h"
#include "Settings.h"

#include <fstream>
#include <string>

namespace
{
    Settings g_settings;

    void LoadIni()
    {
        std::ifstream file("Data/SKSE/Plugins/NoUnderwaterReading.ini");
        const int bad = ReadSettings(file, g_settings);
        if (bad) SKSE::log::warn("INI: {} line(s) not understood", bad);
        SKSE::log::info("underwater={} air={} combat={} darkness={} level={}", g_settings.underwater,
            g_settings.air, g_settings.combat, g_settings.darkness, g_settings.darknessLevel);
    }

    // Asks the game the same question as the GetLightLevel condition.
    bool LightBelow(RE::PlayerCharacter* player, float limit)
    {
        RE::TESConditionItem test;
        test.data.functionData.function = RE::FUNCTION_DATA::FunctionID::kGetLightLevel;
        test.data.flags.opCode = RE::CONDITION_ITEM_DATA::OpCode::kLessThan;
        test.data.comparisonValue.f = limit;
        RE::ConditionCheckParams params(player, player);
        return test.IsTrue(params);
    }

    // The log gets the approximate light level, to help with choosing the threshold.
    bool TooDark(RE::PlayerCharacter* player)
    {
        if (!g_settings.darkness || g_settings.darknessLevel <= 0.f) return false;
        int level = 0;
        while (level < 150 && !LightBelow(player, static_cast<float>(level + 5))) level += 5;
        const bool dark = LightBelow(player, g_settings.darknessLevel);
        SKSE::log::info("light level about {}-{}, too dark: {}", level, level + 5, dark);
        return dark;
    }

    // Returns the message to show if the player cannot read now, otherwise nullptr.
    const std::string* WhyBlocked()
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!player) return nullptr;
        const auto* state = player->AsActorState();
        if (g_settings.underwater && state && state->IsSwimming()) return &g_settings.textUnderwater;
        if (g_settings.air && (player->IsInMidair() || player->IsInJumpState())) return &g_settings.textAir;
        if (g_settings.combat && player->IsInCombat()) return &g_settings.textCombat;
        if (TooDark(player)) return &g_settings.textDarkness;
        return nullptr;
    }

    bool Block()
    {
        const auto* why = WhyBlocked();
        // An empty text in the INI blocks without showing a message.
        if (why && !why->empty()) RE::SendHUDMessage::ShowHUDMessage(why->c_str());
        return why != nullptr;
    }

    // TESObjectBOOK::Read: teaches the skill or spell and marks the book as read.
    // Returns true if the book was used up (spell tomes).
    struct Read
    {
        static bool thunk(RE::TESObjectBOOK* book, RE::TESObjectREFR* reader)
        {
            if (reader == RE::PlayerCharacter::GetSingleton() && Block()) {
                return false;
            }
            return func(book, reader);
        }
        static inline REL::Relocation<decltype(thunk)> func{ RELOCATION_ID(17439, 17842) };
    };

    // The game function that opens the book menu.
    struct OpenBook
    {
        static void thunk(const RE::BSString& description, const RE::ExtraDataList* extra,
            RE::TESObjectREFR* ref, RE::TESObjectBOOK* book, const RE::NiPoint3& pos,
            const RE::NiMatrix3& rot, float scale, bool useDefaultPos)
        {
            if (Block()) {
                return;
            }
            func(description, extra, ref, book, pos, rot, scale, useDefaultPos);
        }
        static inline REL::Relocation<decltype(thunk)> func{ RELOCATION_ID(50122, 51053) };
    };

    bool IsBook(const RE::TESBoundObject* object)
    {
        return object && object->Is(RE::FormType::Book);
    }

    // Activating a book in the world. Stopped here, before its scripts (OnActivate)
    // can start a quest.
    struct Activate
    {
        static bool thunk(RE::TESObjectREFR* target, RE::TESObjectREFR* activator, std::uint8_t arg2,
            RE::TESBoundObject* object, std::int32_t count, bool defaultOnly)
        {
            if (target && activator == RE::PlayerCharacter::GetSingleton() &&
                IsBook(target->GetBaseObject()) && Block()) {
                return false;
            }
            return func(target, activator, arg2, object, count, defaultOnly);
        }
        static inline REL::Relocation<decltype(thunk)> func{ RELOCATION_ID(19369, 19796) };
    };

    // Choosing a book in the inventory "equips" it, which runs OnEquipped scripts.
    struct Equip
    {
        static void thunk(RE::ActorEquipManager* manager, RE::Actor* actor, RE::TESBoundObject* object,
            RE::ExtraDataList* extra, std::uint32_t count, const RE::BGSEquipSlot* slot,
            bool queue, bool force, bool sounds, bool applyNow)
        {
            if (actor == RE::PlayerCharacter::GetSingleton() && IsBook(object) && Block()) {
                return;
            }
            func(manager, actor, object, extra, count, slot, queue, force, sounds, applyNow);
        }
        static inline REL::Relocation<decltype(thunk)> func{ RELOCATION_ID(37938, 38894) };
    };

    template <class Hook>
    void Install(const char* name)
    {
        const auto text = REL::Module::get().segment(REL::Segment::textx);
        const auto sites = FindCalls(reinterpret_cast<const std::uint8_t*>(text.address()),
            text.size(), Hook::func.address());

        auto& trampoline = SKSE::GetTrampoline();
        for (const auto& site : sites) {
            if (site.isCall) {
                trampoline.write_call<5>(site.address, Hook::thunk);
            } else {
                trampoline.write_branch<5>(site.address, Hook::thunk);
            }
            SKSE::log::info("{}: hooked {} at {:X}", name, site.isCall ? "call" : "jump",
                site.address - REL::Module::get().base());
        }
        if (sites.empty()) {
            SKSE::log::error("{}: nothing to hook, this part will not work", name);
        }
    }
}

SKSEPluginLoad(const SKSE::LoadInterface* skse)
{
    SKSE::Init(skse, { .trampoline = true, .trampolineSize = 512 });

    if (REL::Module::IsVR()) {
        SKSE::log::error("Skyrim VR is not supported");
        return false;
    }

    LoadIni();
    Install<Activate>("ActivateRef");
    Install<Equip>("EquipObject");
    Install<Read>("Read");
    Install<OpenBook>("OpenBookMenu");

    SKSE::log::info("NoUnderwaterReading loaded");
    return true;
}
