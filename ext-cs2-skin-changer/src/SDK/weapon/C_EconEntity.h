#include "../../../ext/offsets.h"
#include "../ext/mem.h"

#include "../../../ext/sigs.h"
bool SkinChangerVerboseLogs();

#include "../CEconItemAttributeManager.h"
#include "../entity/C_CS2HudModelArms.h"

#include "weapon.h"

#pragma once

//SkinInfo_t GetSkin(const uintptr_t item)
//{
//    const WeaponsEnum weaponType = mem.Read<WeaponsEnum>(item + Offsets::m_iItemDefinitionIndex);
//
//    switch (weaponType)
//    {
//    case WeaponsEnum::UspS:
//        return SkinInfo_t(653, true);
//    case WeaponsEnum::Awp:
//        return SkinInfo_t(344, true);
//    case WeaponsEnum::Scar20:
//        return SkinInfo_t(312, true);
//    }
//
//    return SkinInfo_t{ 0, false, std::string(), WeaponsEnum::none };
//}

SkinInfo_t GetSkin(const uintptr_t item)
{
    const WeaponsEnum weaponType = mem.Read<WeaponsEnum>(item + Offsets::m_iItemDefinitionIndex);

    return skinManager->GetSkin(weaponType);
    
    //switch (weaponType)
    //{
    //    // Pistols
    //case WeaponsEnum::Glock:
    //    return SkinInfo_t(38, false);   // Fade
    //
    //case WeaponsEnum::UspS:
    //    return SkinInfo_t(653, true);   // Neo-Noir
    //
    //case WeaponsEnum::P200:
    //    return SkinInfo_t(389, false);  // Fire Elemental
    //
    //case WeaponsEnum::Deagle:
    //    return SkinInfo_t(351, false);  // Conspiracy
    //
    //    // Rifles
    //case WeaponsEnum::Ak47:
    //    return SkinInfo_t(675, false);  // Empress
    //
    //case WeaponsEnum::M4A1Silencer:
    //    return SkinInfo_t(681, true);   // Nightmare
    //
    //case WeaponsEnum::M4A4:
    //    return SkinInfo_t(309, true);  // Howl
    //
    //case WeaponsEnum::Awp:
    //    return SkinInfo_t(344, true);   // Dragon Lore
    //
    //case WeaponsEnum::Famas:
    //    return SkinInfo_t(919, false);  // Commemoration
    //
    //case WeaponsEnum::Galil:
    //    return SkinInfo_t(428, false);  // Eco
    //
    //    // SMGs
    //case WeaponsEnum::Mp9:
    //    return SkinInfo_t(734, false);  // Starlight Protector
    //
    //case WeaponsEnum::Mac10:
    //    return SkinInfo_t(433, false);  // Neon Rider
    //
    //case WeaponsEnum::Mp7:
    //    return SkinInfo_t(1020, false); // Bloodsport
    //
    //    // Heavy
    //case WeaponsEnum::Nova:
    //    return SkinInfo_t(537, false);  // Hyper Beast
    //
    //case WeaponsEnum::Xm1014:
    //    return SkinInfo_t(850, false);  // Incinegator
    //
    //case WeaponsEnum::Scar20:
    //    return SkinInfo_t(312, true);   // Cyrex
    //
    //case WeaponsEnum::G3Sg1:
    //    return SkinInfo_t(511, false);  // The Executioner
    //
    //    // Snipers
    //case WeaponsEnum::Ssg08:
    //    return SkinInfo_t(624, true);  // Dragonfire
    //
    //    // Default
    //default:
    //    return SkinInfo_t{ 0, false, std::string(), WeaponsEnum::none };
    //}
}


// Helper: resolve o CModelState da entidade e grava m_MeshGroupMask (e o dirty
// mask interno, se o ponteiro existir). Em CS2 moderno o jogo reescreve
// m_MeshGroupMask a partir de CDirtyModelInfo a cada frame — por isso também
// gravamos em (m_pDirtyModelData + 0x10), que é o caminho "persistente".
// Se o hardcoded m_pDirtyModelData estiver desatualizado, a escrita do dirty
// mask simplesmente não acontece (ponteiros inválidos são ignorados) e o mesh
// mask ainda é aplicado via fallback.
inline void WriteMeshMaskToModel(const uintptr_t model, const uint64_t mask)
{
    // CRASH FIX: m_pDirtyModelData era um offset HARDCODED (0xD8) de um dump
    // antigo. No build atual esse deslocamento nao e mais ponteiro — a escrita
    // seguia para enderecos aleatorios dentro do heap do CS2 e corrompia
    // memoria do jogo (crash ao entrar na partida). Removida; apenas o campo
    // oficial do dumper (CModelState::m_MeshGroupMask) e escrito agora.
    mem.Write<uint64_t>(model + Offsets::m_MeshGroupMask, mask);
}

// Caminho oficial ate CModelState (a2x/cs2-dumper 2026-12-08):
//   entity -> m_CBodyComponent (CBodyComponentSkeletonInstance*)
//          -> +0x80 m_skeletonInstance (CSkeletonInstance, campo embutido)
//          -> +0x140 m_modelState (CModelState)
// CRASH FIX: o caminho antigo usava m_pGameSceneNode + m_modelState com offsets
// do dump de MAIO/2026 (node 0x330 / modelState 0x150). alem de errado
// estruturalmente, os valores estavam desatualizados — a soma caia fora do
// objeto CModelState e WriteProcessMemory corrompia o heap do jogo (crash ao
// entrar na partida). Usamos agora SOMENTE os valores do dump novo, resolvidos
// direto dos headers do dumper.
inline uintptr_t GetModelStateAddress(const uintptr_t ent)
{
    if (!ent || ent < 0x10000 || ent > 0x7FFFFFFFFFFFULL) return 0;
    const uintptr_t body = mem.Read<uintptr_t>(
        ent + cs2_dumper::schemas::client_dll::C_BaseEntity::m_CBodyComponent);
    if (!body || body < 0x10000 || body > 0x7FFFFFFFFFFFULL) return 0;
    // Valida que m_CBodyComponent realmente aponta para memoria commitada
    // no processo alvo antes de devolver o endereco derivado.
    if (!mem.IsAllocated(body)) return 0;
    return body + cs2_dumper::schemas::client_dll::CBodyComponentSkeletonInstance::m_skeletonInstance
               + cs2_dumper::schemas::client_dll::CSkeletonInstance::m_modelState;
}

// Verificação pós-regeneração: confirma se o jogo REALMENTE trocou o modelo da
// arma para o da skin selecionada. Quando uma paint kit não existe para aquela
// arma no build atual do jogo, o CS2 cai silenciosamente no modelo vanilla —
// é exatamente o sintoma "clico na skin e continua a skin padrão". Este log
// mostra qual modelo está montado agora em cada arma.
inline std::string GetWeaponModelName(const uintptr_t ent)
{
    const uintptr_t model = GetModelStateAddress(ent);
    if (!model) return "<no-model>";
    return mem.ReadCUtlSymbolLarge(model + cs2_dumper::schemas::client_dll::CModelState::m_ModelName);
}

// Escreve o conjunto completo de fallbacks + identidade custom num item.
// CRASH FIX / SKIN FIX: as skins so "pegam" quando o CS2 trata o item como
// customizado COMPLETO: ItemIDHigh=-1 exige tambem m_OriginalOwnerXuid* = 0 e
// m_iAccountID = steamid do jogador, senao a validacao de dono falha e o jogo
// descarta os fallbacks (skin padrao). Antes so Paint/wear/seed eram escritos.
inline void WriteFullFallbacks(const uintptr_t weapon, const uintptr_t item,
                               const int32_t paint, const float wear, const int32_t seed)
{
    mem.Write<int32_t>(weapon + Offsets::m_nFallbackPaintKit,  paint);
    mem.Write<int32_t>(weapon + Offsets::m_nFallbackSeed,      seed);
    mem.Write<float>  (weapon + Offsets::m_flFallbackWear,     wear);
    mem.Write<int32_t>(weapon + Offsets::m_nFallbackStatTrak, -1);
    mem.Write<uint32_t>(weapon + Offsets::m_OriginalOwnerXuidLow,  0);
    mem.Write<uint32_t>(weapon + Offsets::m_OriginalOwnerXuidLow + 4, 0);
    // m_iAccountID do item = conta que "possui" a skin custom
    const uintptr_t ctrl = GetLocalController();
    if (ctrl)
    {
        // CBasePlayerController::m_steamID (uint64 @ 0x788) — os 32 bits baixos
        // sao exatamente o AccountID que o item customizado deve reportar.
        const uint32_t accountID = mem.Read<uint32_t>(
            ctrl + cs2_dumper::schemas::client_dll::CBasePlayerController::m_steamID);
        mem.Write<uint32_t>(item + Offsets::m_iAccountID, accountID);
    }
}


void SetMeshMask(const uintptr_t ent, const uint64_t mask)
{
    // Usa o caminho OFICIAL ate CModelState (m_CBodyComponent -> skeleton ->
    // modelState). O antigo "node + m_modelState" escrevia fora do objeto.
    const uintptr_t model = GetModelStateAddress(ent);
    if (!model) return;

    // BUGFIX: antes havia um loop `for (int i = 0; i < 700; i++)` escrevendo o
    // MESMO endereço 700 vezes por tentativa, com Sleep(5) entre tentativas.
    // Isso bloqueava o loop principal por ~15ms POR ARMA (e mais ~15ms para a
    // arma HUD) e não aumentava a chance de sucesso — a primeira escrita já
    // vale. Agora fazemos poucas escritas idempotentes sem travar o tick.
    for (int attempt = 0; attempt < 3; attempt++)
    {
        WriteMeshMaskToModel(model, mask);

        if (mem.Read<uint64_t>(model + Offsets::m_MeshGroupMask) == mask)
            break;
    }
}

// Esconde/apresenta o mesh alternativo de skins "legacy" (modelos antigos).
// A máscara correta NÃO é (bUsesOldModel + 1): o bit 0 é sempre o corpo base
// do modelo (escondê-lo deixa a arma INVISÍVEL). A máscara válida é
// "todos os grupos visíveis, exceto exatamente UM grupo custom alternativo".
// Estratégia: lemos a máscara atual do jogo (que já mantém todos os grupos
// padrão ativos) e alternamos um único bit custom (>= 3):
//   - skin legacy : garante que o bit custom está LIGADO (mesh antigo visível)
//   - skin normal : garante que o bit custom está DESLIGADO (mesh novo visível)
// O bit escolhido é o menor grupo custom acima do corpo base; se nenhum for
// detectável, caímos para o bit 3 (comportamento consistente entre ciclos).
inline void ApplyLegacyMesh(const uintptr_t ent, const bool useLegacy)
{
    if (!ent) return;
    // CRASH FIX: usava m_pGameSceneNode + m_modelState (caminho errado — escrevia
    // fora do CModelState). Agora usa GetModelStateAddress (m_CBodyComponent ->
    // m_skeletonInstance -> m_modelState), o caminho oficial do dumper.
    const uintptr_t model = GetModelStateAddress(ent);
    if (!model) return; // modelo ainda não carregado — nada a fazer
    const uint64_t current = mem.Read<uint64_t>(model + Offsets::m_MeshGroupMask);
    if (!current) return; // modelo ainda não carregado — nada a fazer

    // Encontra o menor bit custom plausível (ignora o corpo base, bit 0).
    uint64_t customBit = 0;
    for (int b = 1; b < 64; ++b)
    {
        if (!(current & (1ull << b)))
        {
            customBit = (1ull << b);
            break;
        }
    }
    if (!customBit)
        customBit = (1ull << 3); // fallback determinístico

    const uint64_t mask = useLegacy ? (current | customBit)
                                    : (current & ~customBit);
    WriteMeshMaskToModel(model, mask);
}

void UpdateHud(const uintptr_t weapon, const uint32_t delay = 200)
{
    const uintptr_t Identity = mem.Read<uintptr_t>(weapon + Offsets::m_pEntity);

    mem.Write<uint32_t>(Identity + Offsets::m_flags, HideHudFlag);

    Sleep(delay);

    mem.Write<uint32_t>(Identity + Offsets::m_flags, NULL);
}

// Valida que o endereco pertence a um modulo executavel do jogo.
// Enderecos stale apos update do jogo caem aqui — chamar CreateRemoteThread
// num endereco invalido encerra a thread remota na hora (a "regeneracao" nunca
// roda e a skin fica vanilla) ou, pior, executa lixo como codigo -> crash.
inline bool IsFnInsideGameModule(const uintptr_t fn)
{
    const uintptr_t clientBase = mem.GetModuleBase(L"client.dll");
    const uintptr_t cs2Base = Sigs::FindTargetModuleBase(L"cs2.exe");
    const bool inClient = clientBase && fn >= clientBase && fn <= clientBase + 0x8000000ULL;
    const bool inCs2    = cs2Base     && fn >= cs2Base     && fn <= cs2Base     + 0x1000000ULL;
    return inClient || inCs2;
}

// Dispara CCSPlayer_InventoryServices::RegenerateWeaponSkins no processo do
// jogo via CreateRemoteThread (sem argumento). Retorna true se chamou.
inline bool TriggerWeaponRegeneration()
{
    static ULONGLONG lastCall = 0;
    static int retryCount = 0;          // re-resolucoes ja tentadas
    constexpr ULONGLONG kMinIntervalMs = 2000;
    constexpr int kMaxRetries = 5;      // tenta em ~3 ciclos de reaplicacao (1,5s cada)
    constexpr ULONGLONG kRetryDelayMs = 5000;

    const ULONGLONG now = GetTickCount64();
    if (now - lastCall < kMinIntervalMs)
        return false;

    // BUGFIX (causa raiz do "no jogo fica sempre na skin padrao"):
    //   main.cpp resolvia a funcao UMA unica vez, logo apos Connect(), quando o
    //   CS2 ainda esta no menu/main. Nesse momento os modulos (client.dll etc.)
    //   ainda nem estao mapeados: FindRegenBySymbols() falha e o sigscan global
    //   retorna 0. O resultado era armazenado em `const auto RegenerateWeaponSkins`
    //   (sigs.h) e NUNCA era re-resolvido depois — TriggerWeaponRegeneration()
    //   saia por `if (!fn) return false;` para sempre. As skins eram escritas na
    //   memoria (por isso o menu mostrava tudo certo), mas o jogo jamais era
    //   avisado para regenerar os modelos -> renderizacao continuava vanilla.
    //   Agora: se o cache esta vazio/invalido, re-resolvemos AQUI, a cada chamada
    //   (rate-limited), inclusive dentro do loop principal — tarde o suficiente
    //   para os modulos ja existirem.
    uintptr_t fn = Sigs::RegenerateWeaponSkins;

    // Stale? (update do jogo durante a sessao, ou endereco fora dos modulos)
    if (fn && !IsFnInsideGameModule(fn))
    {
        std::cerr << "[REGEN] cache stale em 0x" << std::hex << fn << std::dec
                  << " (fora dos modulos) - re-resolvendo\n";
        fn = 0;
        const_cast<uintptr_t&>(Sigs::RegenerateWeaponSkins) = 0;
        retryCount = 0;
    }

    if (!fn)
    {
        if (retryCount >= kMaxRetries)
            return false; // desiste silenciosamente (log ja foi feito na 1a tentativa)
        retryCount++;
        lastCall = now;

        fn = Sigs::FindRegenerateWeaponSkins();
        if (fn && !IsFnInsideGameModule(fn))
        {
            // Sigscan pode casar numa base stale enquanto o jogo carrega/mapa
            // mudou — nao confiar nesse endereco ate validar de novo.
            std::cerr << "[REGEN] endereco resolvido 0x" << std::hex << fn << std::dec
                      << " fora dos modulos do jogo - descartado (tentativa "
                      << retryCount << "/" << kMaxRetries << ")\n";
            fn = 0;
        }
        if (!fn)
        {
            // Adiar proxima tentativa: no menu do CS2 os modulos podem ainda nao
            // estar carregados; ao entrar na partida eles aparecem e uma nova
            // resolucao entao funciona.
            Sleep(kRetryDelayMs);
            return false;
        }
        const_cast<uintptr_t&>(Sigs::RegenerateWeaponSkins) = fn;
        std::cout << "[REGEN] RegenerateWeaponSkins resolvida em tempo de execucao @ 0x"
                  << std::hex << fn << std::dec << "\n";
    }

    // Revalida o prólogo no momento da chamada: se o CS2 atualizou desde a
    // conexão, o endereço antigo aponta para lixo — abortar aqui é melhor
    // que crashar o jogo.
    if (!Sigs::HasValidPrologue(fn))
    {
        std::cerr << "[REGEN] prologo invalido em 0x" << std::hex << fn << std::dec
                  << " - regeneracao ignorada (reabra o tool apos update do jogo)\n";
        const_cast<uintptr_t&>(Sigs::RegenerateWeaponSkins) = 0;
        retryCount = 0; // endereco era lixo -> permite re-resolver do zero
        return false;
    }

    lastCall = now;
    mem.CallThread(fn, nullptr);
    if (SkinChangerVerboseLogs())
        std::cout << "[REGEN] RegenerateWeaponSkins() disparada @ 0x"
                  << std::hex << fn << std::dec << "\n";
    return true;
}

// ============================================================================
// UpdateWeapons — dispara a REGENERAÇÃO REAL dos modelos no CS2.
//
// POR QUE AS SKINS NÃO APARECIAM ANTES:
//   Escrever fallbacks + atributos + m_iItemIDHigh=-1 marca o item como
//   customizado, mas quem lê esses dados e troca o mesh/modelo é a função
//   interna do jogo CCSPlayer_InventoryServices::RegenerateWeaponSkins().
//   As flagzinhas m_bAttachmentDirty / m_nUnloadedModelIndex NÃO fazem o
//   viewmodel recarregar a skin — sem chamar a regeneração, a arma continua
//   renderizando o modelo vanilla para sempre (exatamente o sintoma relatado:
//   "seleciona no menu, mostra no painel, mas no jogo fica a skin padrão").
//
// POR QUE É SEGURO AGORA (crash anterior resolvido):
//   1. O endereço vem de FindRegenBySymbols() — símbolo público "Regenerate-
//      WeaponSkins" exportado pelo cs2.exe, traduzido para client.dll e
//      validado pelo prólogo real (sub rsp,...) — não é mais falso positivo
//      de sigscan cega em função errada.
//   2. A thread remota roda SEM argumento, i.e. no modo "regen tudo do
//      local", que é o mesmo caminho invocado pelo console do próprio jogo
//      (cc_reloaditems). Não escrevemos em código nem tocamos locks externos.
//   3. Rate-limit de 2s por chamada + cooldown pós-troca-de-arma imposto pelo
//      loop principal — elimina a corrida que derrubava o jogo ao trocar arma
//      rapidamente (regeneração disparada enquanto o loadout ainda muda).
void UpdateWeapons(const std::vector<uintptr_t>& weapons)
{
    // Flags baratas por arma (reforço de hidratação de anexos).
    for (const uintptr_t weapon : weapons)
    {
        if (!weapon || weapon < 0x10000) continue;
        if (!mem.IsAllocated(weapon)) continue;
        mem.Write<int32_t>(weapon + Offsets::m_nUnloadedModelIndex, -1);
        mem.Write<bool>   (weapon + Offsets::m_bAttachmentDirty, true);
    }

    TriggerWeaponRegeneration();
}

//inline uintptr_t GetVdata(const uintptr_t& pWeapon)
//{
//    return mem.Read<uintptr_t>(pWeapon + Offsets::m_pVdata);
//}
//
//inline bool IsMeleeWeapon(const uintptr_t& pWeapon)
//{
//    return mem.Read<bool>(GetVdata(pWeapon) + Offsets::m_bMeleeWeapon);
//}

//inline CSWeaponType GetWeaponType(const uintptr_t& pWeapon)
//inline uint32_t GetWeaponType(const uintptr_t& pWeapon)
//{
//    return mem.Read<uint32_t>(GetVdata(pWeapon) + Offsets::m_WeaponType);
//}
//
//inline void SetWeaponType(const uintptr_t& pWeapon, const CSWeaponType type)
//{
//    mem.Write<CSWeaponType>(GetVdata(pWeapon) + Offsets::m_WeaponType, type);
//}