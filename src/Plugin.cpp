// SPDX-License-Identifier: GPL-3.0-only
// NoUnderwaterReading: the player cannot read books or notes while swimming.
#include "FindCalls.h"

namespace
{
    bool Swimming()
    {
        const auto* player = RE::PlayerCharacter::GetSingleton();
        const auto* state = player ? player->AsActorState() : nullptr;
        return state && state->IsSwimming();
    }

    void Notify()
    {
        RE::SendHUDMessage::ShowHUDMessage("You can't read underwater.");
    }

    // TESObjectBOOK::Read: teaches the skill or spell and marks the book as read.
    // Returns true if the book was used up (spell tomes).
    struct Read
    {
        static bool thunk(RE::TESObjectBOOK* book, RE::TESObjectREFR* reader)
        {
            if (reader == RE::PlayerCharacter::GetSingleton() && Swimming()) {
                Notify();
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
            if (Swimming()) {
                Notify();
                return;
            }
            func(description, extra, ref, book, pos, rot, scale, useDefaultPos);
        }
        static inline REL::Relocation<decltype(thunk)> func{ RELOCATION_ID(50122, 51053) };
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

    Install<Read>("Read");
    Install<OpenBook>("OpenBookMenu");

    SKSE::log::info("NoUnderwaterReading loaded");
    return true;
}
