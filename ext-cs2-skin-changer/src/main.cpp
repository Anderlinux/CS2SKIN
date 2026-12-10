#include "menu.h"
#include "SDK/entity/CWeaponServices.h"
#include "SDK/weapon/C_EconEntity.h"
#include "SDK/CEconItemAttributeManager.h"
#include "StateSync.hpp"
#include "config.h"
#include <windows.h>
#include <thread>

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

    // Dump da base de skins em thread separada: antes era síncrono e bloqueava
    // o loop inteiro enquanto baixava skins.json do GitHub; sem internet o
    // programa "congelava" e nada parecia funcionar. Agora o overlay/menu abre
    // imediatamente e as skins entram no ar assim que o download termina.
    std::thread([] {
        skindb->Dump();
        ForceUpdate = true; // reaplica configs já carregadas quando o DB ficar pronto
    }).detach();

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

            // Troca de arma: o CS2 pode ressincronizar o item do estado de rede e
            // sobrescrever as escritas feitas na arma anterior — forca um ciclo.
            static uint32_t lastActiveHandle = 0;
            const uint32_t activeHandle = mem.Read<uint32_t>(pWeaponServices + Offsets::m_hActiveWeapon);
            if (activeHandle != lastActiveHandle)
            {
                lastActiveHandle = activeHandle;
                ForceUpdate = true;
            }

            if (skinManager->MusicKit.id > 0)
                mem.Write<uint16_t>(inventoryServices + Offsets::m_unMusicID, skinManager->MusicKit.id);

            bool ShouldUpdate = false;
            const std::vector<uintptr_t> weapons = GetWeapons(localPlayer);
            if (weapons.empty()) { Sleep(200); continue; }

            // Reaplicção periódica — pega os casos em que o jogo resetou o estado
            // sem mudança detectável de pawn/lifeState (troca de round, compra etc.)
            const ULONGLONG now = GetTickCount64();
            if (now - lastReapply >= kReapplyIntervalMs)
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

                const SkinInfo_t skin = GetSkin(item);

                // BUGFIX CRÍTICO: antes existia um atalho
                //   "if (m_iItemIDHigh == -1) continue;"
                // que pulava TODAS as armas já marcadas como customizadas.
                // Como m_iItemIDHigh persiste -1 no estado da rede entre
                // sessões/ticks, clicar numa skin nova NÃO reaplicava nada:
                // o ciclo de troca (0 -> regenerar -> -1) só acontecia uma vez.
                // Agora detectamos mudanças comparando o paint realmente
                // gravado na memória com o paint selecionado no menu.
                int32_t curPaint = mem.Read<int32_t>(weapon + Offsets::m_nFallbackPaintKit);
                if (curPaint <= 0 && skin.Paint)
                {
                    // Fallback zerado mas ItemIDHigh == -1: o jogo provavelmente
                    // já materializou os atributos dinâmicos — lê o paint real.
                    const CPtrGameVector attrs =
                        mem.Read<CPtrGameVector>(item + Offsets::m_AttributeList + Offsets::m_Attributes);
                    if (attrs.ptr > 0x10000 && attrs.size > 0 && attrs.size <= MaxEconItemAttributeManager)
                    {
                        const CEconItemAttribute a0 =
                            mem.Read<CEconItemAttribute>(attrs.ptr); // def 6 = Paint
                        if (a0.defIndex == ItemAttributeDefinitions::Paint)
                            curPaint = static_cast<int32_t>(a0.value);
                    }
                }

                const bool alreadyApplied = (static_cast<uint32_t>(mem.Read<uint32_t>(item + Offsets::m_iItemIDHigh))
                                                 == static_cast<uint32_t>(-1))
                                            && (curPaint == skin.Paint);

                if (alreadyApplied && !ForceUpdate)
                    continue; // nada mudou — não perturba o estado da arma

                // Reaplica do zero: limpa ItemIDHigh e remove atributos dinâmicos
                // antigos para que Create() consiga reinstalar o novo conjunto.
                mem.Write<uint32_t>(item + Offsets::m_iItemIDHigh, 0);
                econItemAttributeManager.Remove(item);

                if (!skin.Paint)
                {
                    // Usuário voltou para a skin padrão (Vanilla): arma limpa,
                    // sem fallback e sem atributos customizados.
                    mem.Write<uint32_t>(weapon + Offsets::m_nFallbackPaintKit, 0);
                    ShouldUpdate = true;
                    continue;
                }

                mem.Write<uint32_t>(weapon + Offsets::m_nFallbackPaintKit, skin.Paint);
                mem.Write<float>(weapon + Offsets::m_flFallbackWear, 0.01f);
                mem.Write<int32_t>(weapon + Offsets::m_nFallbackSeed, 0);
                // Marca o item como customizado DEPOIS das escritas — é isso que
                // faz o CS2 regenerar o modelo lendo os fallbacks/atributos.
                mem.Write<uint32_t>(item + Offsets::m_iItemIDHigh, static_cast<uint32_t>(-1));

                // Mesh alternativo p/ skins legacy (modelos antigos).
                // OBSERVAÇÃO: a máscara antiga (bUsesOldModel + 1) ligava/desligava
                // o bit 0 = corpo base do modelo, deixando a arma invisível ou sem
                // efeito. ApplyLegacyMesh alterna apenas um grupo custom, mantendo
                // o corpo sempre visível.
                const uintptr_t hudWeapon = GetHudWeapon(weapon);
                ApplyLegacyMesh(weapon,    skin.bUsesOldModel);
                if (hudWeapon)
                    ApplyLegacyMesh(hudWeapon, skin.bUsesOldModel);

                econItemAttributeManager.Create(item, skin);
                ShouldUpdate = true;

                if (SkinChangerVerboseLogs())
                    std::cout << "[APPLY] wep=" << defIndex << " paint=" << skin.Paint << "\n";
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
