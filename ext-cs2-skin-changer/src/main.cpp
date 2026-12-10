#include "menu.h"
#include "SDK/entity/CWeaponServices.h"
#include "SDK/weapon/C_EconEntity.h"
#include "SDK/CEconItemAttributeManager.h"
#include "StateSync.hpp"
#include "config.h"
#include <windows.h>

int main()
{
#ifdef _WIN32
    SetConsoleOutputCP(65001);
#endif

    std::cout << "Aguardando CS2...\n";
    while (!mem.Connect(L"cs2.exe"))
    {
        Sleep(2000);
    }
    std::cout << "Conectado ao CS2 (PID " << mem.processId << ")\n";

    // BUGFIX: a assinatura de RegenerateWeaponSkins era escaneada ANTES de o CS2 estar
    // conectado. O construtor de Memory falha (throw) quando cs2.exe ainda não rodou,
    // então `mem.hProcess` era null e o SigScan retornava 0 -> Sigs::RegenerateWeaponSkins
    // ficava 0 para SEMPRE (UpdateWeapons nunca chamava a função do jogo).
    // Agora reconectamos o sig NESTE ponto, com o processo já aberto.
    if (!Sigs::RegenerateWeaponSkins)
    {
        const uintptr_t regenerated = Sigs::FindRegenerateWeaponSkins();
        if (regenerated)
        {
            const_cast<uintptr_t&>(Sigs::RegenerateWeaponSkins) = regenerated;

            // Patch do displacement da instrução em regenerated+0x52:
            // aponta o offset de m_iItemIDHigh (dentro de C_EconItemView) para o início
            // da lista de atributos dinâmicos, forçando o CS2 a tratar o item como
            // "customizado" e regenerar as skins ao chamar RegenerateWeaponSkins.
            // OBS: 0x52 é um hardcoded RISCOSO — se o CS2 atualizar, valide no x64dbg.
            mem.Write<uint16_t>(regenerated + 0x52,
                static_cast<uint16_t>(Offsets::m_AttributeManager + Offsets::m_Item +
                                      Offsets::m_AttributeList + Offsets::m_Attributes));
            std::cout << "RegenerateWeaponSkins patcheado\n";
        }
        else
        {
            // Aviso explícito: sem essa função o jogo NUNCA regenera os modelos de
            // skin — as mudanças ficam invisíveis dentro do jogo (skin padrão).
            std::cerr << "AVISO: assinatura de RegenerateWeaponSkins nao encontrada!\n"
                         "       As skins serao escritas na memoria mas o jogo nao vai\n"
                         "       re-renderiza-las. Atualize as patterns em ext/sigs.h.\n";
        }
    }

    // Dump síncrono — igual ao projeto de referência
    skindb->Dump();

    InitMenu();

    configManager->Setup();
    configManager->AutoLoad();

    std::cout << "Skin Changer ativo! INSERT para abrir o menu.\n";

    uintptr_t lastLocalPlayer = 0;
    uint8_t   lastLifeState   = 0;

    // BUGFIX: o jogo rescreve m_iItemIDHigh / atributos dinâmicos quando o
    // jogador troca de arma, morre ou inicia novo round. Sem reaplicação
    // periódica, a skin some e volta a "skin padrão" mesmo depois de aplicada.
    // A cada ~1,5s forçamos um ciclo de re-aplicação (barato: só escritas).
    ULONGLONG lastReapply = GetTickCount64();
    constexpr ULONGLONG kReapplyIntervalMs = 1500;

    while (true)
    {
        try
        {
            // Render
            UpdateActiveMenuDef(GetLocalPlayer());
            OnFrame();

            Sleep(10);

            DWORD exitCode;
            if (!GetExitCodeProcess(mem.hProcess, &exitCode) || exitCode != STILL_ACTIVE)
                break;

            const uintptr_t localController = GetLocalController();
            if (!localController) continue;

            const uintptr_t inventoryServices = mem.Read<uintptr_t>(localController + Offsets::m_pInventoryServices);
            const uintptr_t localPlayer = GetLocalPlayer();
            if (!localPlayer || !inventoryServices) continue;

            const uint8_t lifeState = mem.Read<uint8_t>(localPlayer + cs2_dumper::schemas::client_dll::C_BaseEntity::m_lifeState);
            if (localPlayer != lastLocalPlayer || lifeState != lastLifeState)
            {
                ForceUpdate = true;
                lastLocalPlayer = localPlayer;
                lastLifeState   = lifeState;
            }

            // BUGFIX: o menu chama RequestForceUpdate() (g_RequestForceUpdate), mas o
            // loop principal só observava a variável global `ForceUpdate` de skindb.h.
            // Resultado: clicar numa skin NÃO reaplicava nada — as skins "não funcionavam".
            // Aqui consumimos o flag atômico e propagamos para o ForceUpdate do loop.
            if (g_RequestForceUpdate.exchange(false, std::memory_order_relaxed))
                ForceUpdate = true;

            const uintptr_t pWeaponServices = mem.Read<uintptr_t>(localPlayer + Offsets::m_pWeaponServices);
            if (!pWeaponServices) { Sleep(500); continue; }

            if (skinManager->MusicKit.id > 0)
                mem.Write<uint16_t>(inventoryServices + Offsets::m_unMusicID, skinManager->MusicKit.id);

            bool ShouldUpdate = false;
            const std::vector<uintptr_t> weapons = GetWeapons(localPlayer);
            if (weapons.empty()) { Sleep(200); continue; }

            // Reaplicção periódica — pega os casos em que o jogo resetou o estado
            // sem mudança detectável de pawn/lifeState (troca de round, compra etc.)
            const ULONGLONG now = GetTickCount64();
            if (now - lastReapply >= kReapplyIntervalMs && !skinManager->Skins.empty())
            {
                ForceUpdate = true;
                lastReapply = now;
            }

            // Apply weapon skins
            for (const uintptr_t& weapon : weapons)
            {
                if (!weapon) continue;

                const uintptr_t item    = weapon + Offsets::m_AttributeManager + Offsets::m_Item;
                const uint16_t defIndex = mem.Read<uint16_t>(item + Offsets::m_iItemDefinitionIndex);

                const bool isKnife = (defIndex == 42 || defIndex == 59 ||
                                      (defIndex >= 500 && defIndex <= 526));
                if (isKnife) continue;

                if (ForceUpdate)
                    mem.Write<uint32_t>(item + Offsets::m_iItemIDHigh, 0);

                if (mem.Read<uint32_t>(item + Offsets::m_iItemIDHigh) == static_cast<uint32_t>(-1))
                    continue;

                mem.Write<uint32_t>(item + Offsets::m_iItemIDHigh, static_cast<uint32_t>(-1));

                SkinInfo_t skin = GetSkin(item);
                if (!skin.Paint) continue;

                mem.Write<uint32_t>(weapon + Offsets::m_nFallbackPaintKit, skin.Paint);
                mem.Write<float>(weapon + Offsets::m_flFallbackWear, 0.01f);
                mem.Write<int32_t>(weapon + Offsets::m_nFallbackSeed, 0);

                const uint64_t   mask      = skin.bUsesOldModel + 1;
                const uintptr_t  hudWeapon = GetHudWeapon(weapon);
                if (hudWeapon)
                {
                    SetMeshMask(weapon, mask);
                    SetMeshMask(hudWeapon, mask);
                }

                econItemAttributeManager.Create(item, skin);
                ShouldUpdate = true;
            }

            if (ShouldUpdate || ForceUpdate)
                UpdateWeapons(weapons);

            ForceUpdate = false;

            if (ShouldUpdate)
                configManager->AutoSaveDebounced();
        }
        catch (...) { Sleep(1000); }
    }

    return 0;
}
