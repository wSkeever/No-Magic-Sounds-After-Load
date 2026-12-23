#include "RE/Skyrim.h"
#include "SKSE/SKSE.h"
#include <ClibUtil/editorID.hpp>
using namespace RE;
using namespace SKSE;
using namespace REL;
using namespace clib_util;

namespace NoMagicSoundsAfterLoading {
    const float g_fadeInStart = 2.0f;
    const float g_fadeInEnd = 3.0f;
    bool g_justLoaded = false;
    float g_loadedTime = FLT_MIN;
    BGSSoundCategory* g_soundCategory = nullptr;

    struct MenuOpenCloseSink : public BSTEventSink<MenuOpenCloseEvent> {
        BSEventNotifyControl ProcessEvent(
            const MenuOpenCloseEvent* a_event,
            BSTEventSource<MenuOpenCloseEvent>*
        ) override {
            if (!g_soundCategory) {
                return BSEventNotifyControl::kContinue;
            }
            if (!a_event) {
                return BSEventNotifyControl::kContinue;
            }
            if (a_event->menuName != "Loading Menu") {
                return BSEventNotifyControl::kContinue;
            }
            const auto holder = ScriptEventSourceHolder::GetSingleton();
            if (!holder) {
                return BSEventNotifyControl::kContinue;
            }
            if (a_event->opening) {
                g_justLoaded = true;
                g_soundCategory->SetStaticVolumeMultiplier(0.0f);
            } else {
                g_loadedTime = Calendar::GetSingleton()->GetCurrentGameTime();
            }
            return BSEventNotifyControl::kContinue;
        }
    };
    static MenuOpenCloseSink g_menuOpenCloseSink;

    static void UpdateVolume() {
        if (!g_soundCategory) {
            return;
        }
        if (!g_justLoaded) {
            return;
        }
        const auto calendar = Calendar::GetSingleton();
        if (!calendar) {
            return;
        }
        const auto processTime = calendar->GetCurrentGameTime();
        const auto timescale = calendar->GetTimescale();
        const auto timeElapsed = (processTime - g_loadedTime) * 86400.0f / timescale;
        if (timeElapsed < 0.0f) {
            g_soundCategory->SetStaticVolumeMultiplier(1.0f);
            g_justLoaded = false;
            return;
        }
        if (timeElapsed >= g_fadeInEnd) {
            g_soundCategory->SetStaticVolumeMultiplier(1.0f);
            g_justLoaded = false;
            return;
        }
        if (timeElapsed <= g_fadeInStart) {
            g_soundCategory->SetStaticVolumeMultiplier(0.0f);
            return;
        }
        const auto fadeInProgress = (timeElapsed - g_fadeInStart) / (g_fadeInEnd - g_fadeInStart);
        g_soundCategory->SetStaticVolumeMultiplier(fadeInProgress);
    }

    struct PlayerUpdate {
        static void thunk(RE::PlayerCharacter* a_actor, float a_deltaTime) {
            UpdateVolume();
            func(a_actor, a_deltaTime);
        }
        static inline Relocation<decltype(thunk)> func;
        static constexpr size_t idx{0xAD};
    };

    static void SetUp() {
        auto* dataHandler = TESDataHandler::GetSingleton();
        if (!dataHandler) {
            return;
        }
        g_soundCategory = dataHandler->LookupForm<BGSSoundCategory>(0x800, "NoMagicSoundsAfterLoading.esp");
        if (!g_soundCategory) {
            return;
        }
        const auto soundDescriptorForms = dataHandler->GetFormArray<BGSSoundDescriptorForm>();
        for (const auto& soundDescriptorForm : soundDescriptorForms) {
            if (!soundDescriptorForm) {
                continue;
            }
            const auto editorID = editorID::get_editorID(soundDescriptorForm);
            if (!editorID.starts_with("MAGEnchanted")) {
                continue;
            }
            const auto soundDescriptor = soundDescriptorForm->soundDescriptor;
            if (!soundDescriptor) {
                continue;
            }
            soundDescriptor->category = g_soundCategory;
        }
        if (const auto holder = UI::GetSingleton()) {
            holder->AddEventSink(&g_menuOpenCloseSink);
        }
        Relocation<uintptr_t> vtbl{PlayerCharacter::VTABLE[0]};
        PlayerUpdate::func = vtbl.write_vfunc(PlayerUpdate::idx, PlayerUpdate::thunk);
    }

    SKSEPluginLoad(const SKSE::LoadInterface* skse) {
        SKSE::Init(skse);
        SKSE::GetMessagingInterface()->RegisterListener([](SKSE::MessagingInterface::Message* message) {
            if (message->type == SKSE::MessagingInterface::kDataLoaded) {
                SetUp();
            }
        });

        return true;
    }
}