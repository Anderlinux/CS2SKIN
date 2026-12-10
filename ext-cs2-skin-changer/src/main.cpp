#include "menu.h"
#include "SDK/entity/CWeaponServices.h"
#include "SDK/weapon/C_EconEntity.h"
#include "SDK/CEconItemAttributeManager.h"
#include "StateSync.hpp"
#include "config.h"
#include <windows.h>
#include <dbghelp.h>
#include <tlhelp32.h>
#include <winternl.h>
#include <thread>

#pragma comment(lib, "dbghelp.lib")

// Exibida no console e (futuramente) no menu — ajuda a conferir se o build do
// dump (ext/a2x) bate com o client.dll em execução.
static constexpr const char* kDumpVersion = "a2x/cs2-dumper 2026-12-08";

typedef NTSTATUS(WINAPI* NtQueryInformationProcessFn)(HANDLE, ULONG, PVOID, ULONG, PULONG);

// Descobre o caminho completo do executável do CS2 (para o SymInitialize).
static std::wstring GetProcessExePath(DWORD pid)
{
    std::wstring path(4096, L'\0');
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!h) return {};
    DWORD len = static_cast<DWORD>(path.size());
    if (QueryFullProcessImageNameW(h, 0, path.data(), &len))
        path.resize(len);
    else
        path.clear();
    CloseHandle(h);
    return path;
}

// Converte RVA -> offset de arquivo usando os headers PE do cs2.exe em disco.
// (RVA != file offset: as seções têm alinhamentos diferentes.)
static bool RvaToFileOffset(const std::wstring& exePath, uint64_t rva, uint64_t& fileOff)
{
    fileOff = 0;
    HANDLE hFile = CreateFileW(exePath.c_str(), GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) return false;

    bool ok = false;
    IMAGE_DOS_HEADER dos{};
    IMAGE_NT_HEADERS64 nt{};
    DWORD br = 0;
    if (ReadFile(hFile, &dos, sizeof(dos), &br, nullptr) && br == sizeof(dos) && dos.e_magic == IMAGE_DOS_SIGNATURE &&
        SetFilePointer(hFile, dos.e_lfanew, nullptr, FILE_BEGIN) != INVALID_SET_FILE_POINTER &&
        ReadFile(hFile, &nt, sizeof(nt), &br, nullptr) && br == sizeof(nt) && nt.Signature == IMAGE_NT_SIGNATURE)
    {
        IMAGE_SECTION_HEADER sec[16]{};
        const WORD nsec = nt.FileHeader.NumberOfSections <= 16 ? nt.FileHeader.NumberOfSections : 16;
        SetFilePointer(hFile, dos.e_lfanew + (LONG)sizeof(nt), nullptr, FILE_BEGIN);
        if (ReadFile(hFile, sec, sizeof(IMAGE_SECTION_HEADER) * nsec, &br, nullptr))
        {
            for (WORD i = 0; i < nsec; ++i)
            {
                const uint64_t vaBegin = sec[i].VirtualAddress;
                const uint64_t vaEnd   = vaBegin + sec[i].Misc.VirtualSize;
                if (rva >= vaBegin && rva < vaEnd)
                {
                    fileOff = sec[i].PointerToRawData + (rva - vaBegin);
                    ok = true;
                    break;
                }
            }
        }
    }
    CloseHandle(hFile);
    return ok;
}

// Validação da assinatura de RegenerateWeaponSkins ANTES de patchar o displacement.
// CRASH FIX: este patch escrevia codigo/offsets na TEXT de client.dll. Com o dump
// desatualizado, a LEA encontrada era um FALSO POSITIVO e a escrita corrompia o
// fluxo da funcao real do jogo -> crash ao entrar na partida (a regeneracao roda
// em todo round/troca de arma). Enquanto as patterns nao forem revalidadas no
// build atual, NAO patchamos nada: as skins continuam funcionando 100% via
// fallback attributes + atributos dinamicos instalados pelo Create().
static bool g_regenPatchEnabled = false; // EXT_CS2_SKIN_PATCH_REGEN=1 para reativar

static bool IsRegenPatchEnabled()
{
    static int cached = -1;
    if (cached < 0)
    {
        char buf[8]{};
        cached = (GetEnvironmentVariableA("EXT_CS2_SKIN_PATCH_REGEN", buf, sizeof(buf)) > 0) ? 1 : 0;
    }
    return cached == 1;
}

// Validação do prologo: a funcao real comeca com "sub rsp, imm" (48 83 EC / 48 81 EC).
static bool ValidateRegenPrologue(const uintptr_t func)
{
    if (!func) return false;
    const uint8_t b0 = mem.Read<uint8_t>(func + 0);
    const uint8_t b1 = mem.Read<uint8_t>(func + 1);
    const uint8_t b2 = mem.Read<uint8_t>(func + 2);
    const bool subRspImm8 = (b0 == 0x48 && b1 == 0x83 && b2 == 0xEC); // rex.W sub rsp, imm8
    const bool subRsp32   = (b0 == 0x48 && b1 == 0x81 && b2 == 0xEC); // rex.W sub rsp, imm32
    return subRspImm8 || subRsp32;
}

[[maybe_unused]] static void PatchRegenDisplacement(const uintptr_t regenerated)
{
    if (!IsRegenPatchEnabled())
    {
        std::cout << "[PATCH] patch de displacement DESATIVADO por seguranca "
                     "(crash fix). Skins aplicam via fallbacks. Reative com "
                     "EXT_CS2_SKIN_PATCH_REGEN=1 somente apos revalidar as "
                     "patterns no client.dll atual.\n";
        return;
    }
    if (!ValidateRegenPrologue(regenerated))
    {
        std::cerr << "AVISO: assinatura encontrou um endereco que NAO e o prologo esperado\n"
                     "       de RegenerateWeaponSkins (sub rsp). PATCH ABORTADO para evitar\n"
                     "       crash. As skins ainda serao escritas na memoria.\n";
        return;
    }
    // CRASH FIX: escrevia no offset CEGO +0x52 do endereco achado pela assinatura.
    // A pattern primaria ("48 83 EC ? E8 ...") casa em dezenas de funcoes dentro
    // de client.dll; quando casava numa funcao errada, +0x52 caia em codigo de
    // outra instrucao e corrompia o fluxo -> o jogo fechava ao entrar na partida
    // (exatamente o sintoma relatado). Agora varremos a funcao atras da LEA real
    // "lea reg,[rip+disp32]" que aponta para C_EconEntity::m_AttributeManager e
    // so patchamos ESSA instrucao, apos dupla validacao. Se algo nao conferir,
    // NAO patchamos — as skins continuam funcionando via fallback attributes.
    const uintptr_t clientBase = mem.GetModuleBase(L"client.dll");
    uint64_t leaAddr = 0;
    for (uint64_t off = 0; off < 512 && !leaAddr; ++off)
    {
        const uint8_t b0 = mem.Read<uint8_t>(regenerated + off);
        if (b0 != 0x48 && b0 != 0x4C) continue;
        const uint8_t modrm = mem.Read<uint8_t>(regenerated + off + 1);
        if (modrm != 0x05 && modrm != 0x0D && modrm != 0x15) continue; // [rip+disp32]
        const int32_t disp = mem.Read<int32_t>(regenerated + off + 2);
        const uint64_t next = regenerated + off + 6;
        const uint64_t resolved = static_cast<uint64_t>(static_cast<int64_t>(next) + disp);
        const uint64_t want = clientBase +
            static_cast<uint64_t>(cs2_dumper::schemas::client_dll::C_EconEntity::m_AttributeManager);
        if (resolved == want)
            leaAddr = regenerated + off;
    }

    if (!leaAddr)
    {
        std::cout << "[PATCH] LEA de m_AttributeManager nao encontrada na funcao -\n"
                     "        patch opcional ignorado (sem risco de crash).\n";
        return;
    }

    const uint64_t targetDisp = static_cast<uint64_t>(Offsets::m_Item +
        cs2_dumper::schemas::client_dll::C_EconItemView::m_NetworkedDynamicAttributes);
    // O displacement novo deve apontar exatamente para
    // m_AttributeManager + m_Item + m_NetworkedDynamicAttributes relativo a base.
    const uint64_t expect = clientBase + static_cast<uint64_t>(Offsets::m_AttributeManager +
        Offsets::m_Item + cs2_dumper::schemas::client_dll::C_EconItemView::m_NetworkedDynamicAttributes);
    if (targetDisp > 0x7FFFFFFF || (leaAddr + 6) + targetDisp != expect)
    {
        std::cerr << "[PATCH] verificacao do displacement falhou - patch ignorado.\n";
        return;
    }

    mem.Write<int32_t>(leaAddr + 2, static_cast<int32_t>(targetDisp));
    std::cout << "RegenerateWeaponSkins patcheada (LEA valid @ func+0x" << std::hex
              << (leaAddr - regenerated) << std::dec
              << " -> m_NetworkedDynamicAttributes)\n";
}

// Resolve o endereço REAL de RegenerateWeaponSkins via símbolos públicos da
// Valve (cs2.exe exporta "RegenerateWeaponSkins(void)"). Mais confiável que
// sigscan entre updates do jogo.
[[maybe_unused]] static uintptr_t FindRegenBySymbols()
{
    const std::wstring exePath = GetProcessExePath(mem.processId);
    if (exePath.empty())
    {
        std::cerr << "[SYM] caminho do cs2.exe nao obtido\n";
        return 0;
    }

    SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS | SYMOPT_LOAD_LINES);
    // SymInitialize espera string ANSI; converte o caminho wide -> UTF-8.
    std::string exePathA;
    {
        const int need = WideCharToMultiByte(CP_UTF8, 0, exePath.c_str(), (int)exePath.size(), nullptr, 0, nullptr, nullptr);
        exePathA.resize(need > 0 ? need : 0);
        if (need > 0)
            WideCharToMultiByte(CP_UTF8, 0, exePath.c_str(), (int)exePath.size(), exePathA.data(), need, nullptr, nullptr);
    }
    if (!SymInitialize(mem.hProcess, exePathA.c_str(), TRUE))
    {
        std::cerr << "[SYM] SymInitialize falhou (gle=" << GetLastError() << ")\n";
        return 0;
    }

    uintptr_t result = 0;
    // SYMBOL_INFOW.Name e um buffer de tamanho variavel no FINAL da struct:
    // alocamos uma unica regiao contigua (struct + area de nome) para que
    // SymFromNameW escreva o nome sem estourar nenhuma variavel local.
    constexpr DWORD kMaxNameLen = 255;
    constexpr size_t kNameAreaBytes = (kMaxNameLen + 1) * sizeof(wchar_t);
    std::vector<uint8_t> symBlob(sizeof(SYMBOL_INFOW) + kNameAreaBytes, 0);
    auto* pSym = reinterpret_cast<PSYMBOL_INFOW>(symBlob.data());
    pSym->SizeOfStruct = sizeof(SYMBOL_INFO); // ANSI (dbghelp usa isto p/ layout interno)
    pSym->MaxNameLen   = kMaxNameLen;

    if (SymFromNameW(mem.hProcess, L"RegenerateWeaponSkins", pSym))
    {
        // Address retornado pelo dbghelp é virtual no contexto do processo alvo.
        result = static_cast<uintptr_t>(pSym->Address);

        // Traduz VA(cs2.exe) -> VA(client.dll): localiza o PEB do alvo para
        // ler a lista de módulos e achar a base exata de cs2.exe.
        uintptr_t cs2Base = 0;
        HMODULE self = LoadLibraryW(L"ntdll.dll");
        auto pNtQuery = self ? reinterpret_cast<NtQueryInformationProcessFn>(
            GetProcAddress(self, "NtQueryInformationProcess")) : nullptr;
        if (pNtQuery)
        {
            PROCESS_BASIC_INFORMATION pbi{};
            ULONG retLen = 0;
            if (pNtQuery(mem.hProcess, 0 /*ProcessBasicInformation*/, &pbi, sizeof(pbi), &retLen) == 0 && pbi.PebBaseAddress)
            {
                uintptr_t ldr = mem.Read<uintptr_t>(reinterpret_cast<uintptr_t>(pbi.PebBaseAddress) + 0x18);
                uintptr_t head = mem.Read<uintptr_t>(ldr + 0x20); // InMemoryOrderModuleList.Flink
                uintptr_t cur = head;
                for (int i = 0; i < 256 && cur && cur != head; ++i)
                {
                    const uintptr_t entry = cur - 0x10; // CONTAINING_RECORD (Flink em +0x10)
                    const uintptr_t dllBase = mem.Read<uintptr_t>(entry + 0x30);
                    uintptr_t namePtr = mem.Read<uintptr_t>(entry + 0x48); // US Buffer (UNICODE_STRING*)
                    USHORT nameLen = mem.Read<USHORT>(entry + 0x40);
                    if (namePtr && nameLen && nameLen < 1024)
                    {
                        std::vector<wchar_t> nm(nameLen / 2 + 1, 0);
                        SIZE_T rd = 0;
                        if (ReadProcessMemory(mem.hProcess, reinterpret_cast<LPCVOID>(namePtr), nm.data(), nameLen, &rd) && rd == nameLen)
                        {
                            std::wstring wname(nm.data(), nm.data() + nm.size() - 1);
                            std::transform(wname.begin(), wname.end(), wname.begin(), ::towlower);
                            if (wname.find(L"cs2.exe") != std::wstring::npos)
                            { cs2Base = dllBase; break; }
                        }
                    }
                    cur = mem.Read<uintptr_t>(cur);
                }
            }
        }

        if (cs2Base)
        {
            const uint64_t rva = static_cast<uint64_t>(result) - cs2Base;
            uint64_t fileOff = 0;
            if (RvaToFileOffset(exePath, rva, fileOff))
            {
                const uintptr_t clientBase = mem.GetModuleBase(L"client.dll");
                if (clientBase)
                {
                    const uint8_t b0 = mem.Read<uint8_t>(clientBase + fileOff + 0);
                    const uint8_t b1 = mem.Read<uint8_t>(clientBase + fileOff + 1);
                    const uint8_t b2 = mem.Read<uint8_t>(clientBase + fileOff + 2);
                    if ((b0 == 0x48 && b1 == 0x83 && b2 == 0xEC) ||
                        (b0 == 0x48 && b1 == 0x81 && b2 == 0xEC))
                    {
                        result = clientBase + fileOff;
                        std::cout << "[SYM] RegenerateWeaponSkins via simbolos @ client.dll+0x"
                                  << std::hex << fileOff << std::dec << "\n";
                    }
                    else
                    {
                        std::cerr << "[SYM] simbolo resolveu mas o prologo nao confere; mantendo sigscan\n";
                        result = 0;
                    }
                }
            }
        }
    }
    else
    {
        std::cerr << "[SYM] SymFromName(RegenerateWeaponSkins) falhou (gle=" << GetLastError() << ")\n";
    }

    SymCleanup(mem.hProcess);
    return result;
}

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
    std::cout << "[INFO] dump: " << kDumpVersion
              << " | client.dll @ 0x" << std::hex << mem.GetModuleBase(L"client.dll") << std::dec << "\n";
    if (!Sigs::RegenerateWeaponSkins)
    {
        const uintptr_t regenerated = Sigs::FindRegenerateWeaponSkins();
        if (regenerated)
        {
            const_cast<uintptr_t&>(Sigs::RegenerateWeaponSkins) = regenerated;
            // NAO patchamos displacement: o endereco pode ser um falso positivo
            // de sigscan e escrever em client.dll corrompe o jogo. As skins
            // funcionam via fallbacks + chamada remota segura de regen.
        }
        else
        {
            // Aviso explícito: sem essa função o jogo NUNCA regenera os modelos de
            // skin — as mudanças ficam invisíveis dentro do jogo (skin padrão).
            // NAO e fatal: TriggerWeaponRegeneration() tenta re-resolver a funcao
            // em tempo de execucao dentro do loop (os modulos do jogo podem ainda
            // nao estar carregados neste ponto, ex.: tool aberto no menu do CS2).
            std::cerr << "AVISO: assinatura de RegenerateWeaponSkins nao encontrada AINDA!\n"
                         "       As skins serao escritas na memoria mas o jogo so vai\n"
                         "       re-renderiza-las quando a funcao for resolvida (nova\n"
                         "       tentativa automatica ao entrar numa partida). Se nunca\n"
                         "       resolver, atualize as patterns em ext/sigs.h. (dump: "
                      << kDumpVersion << ")\n";
        }
    }
    else
    {
        // Scan global achou algo — apenas informamos; patch continua desativado.
        std::cout << "[INFO] RegenerateWeaponSkins @ 0x" << std::hex
                  << Sigs::RegenerateWeaponSkins << std::dec
                  << " (patch de displacement desativado por seguranca)\n";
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

    // Cooldown pos-troca-de-arma (ver acima): enquanto ativo, o ciclo pesado de
    // aplicacao e a regeneracao remota ficam pausados; apenas leituras seguem.
    ULONGLONG regenCooldownUntil = 0;
    bool skipHeavyApply = false;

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
            if (!localController) { Sleep(500); continue; }

            const uintptr_t inventoryServices = mem.Read<uintptr_t>(localController + Offsets::m_pInventoryServices);
            const uintptr_t localPlayer = GetLocalPlayer();
            // CRASH GUARD: ao entrar na partida os ponteiros ficam invalidos por
            // alguns frames. Sem essa checagem, pWeaponServices era lido de um
            // endereco lixo e o loop de armas iterava sobre "weaponCount" gigante
            // vindo de memoria aleatoria — as escritas seguintes (fallbacks,
            // ItemIDHigh, attributes) caiaem fora dos objetos do jogo -> crash.
            if (!localPlayer || localPlayer < 0x10000 || !inventoryServices || inventoryServices < 0x10000)
            { Sleep(500); continue; }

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
            if (!pWeaponServices || pWeaponServices < 0x10000) { Sleep(500); continue; }

            // Troca de arma: o CS2 pode ressincronizar o item do estado de rede e
            // sobrescrever as escritas feitas na arma anterior — forca um ciclo.
            static uint32_t lastActiveHandle = 0;
            const uint32_t activeHandle = mem.Read<uint32_t>(pWeaponServices + Offsets::m_hActiveWeapon);
            if (activeHandle != lastActiveHandle)
            {
                lastActiveHandle = activeHandle;
                ForceUpdate = true;
                // CRASH FIX (trocar arma fechava o jogo): durante ~1,2s apos a troca
                // o loadout ainda esta em transicao (switch anim, viewmodel sendo
                // recriado). Disparar RegenerateWeaponSkins nesse intervalo corria
                // com a regeneracao interna do proprio jogo -> crash. Adiamos tanto
                // a reaplicacao pesada quanto a regeneracao remota para depois da
                // transicao terminar.
                regenCooldownUntil = GetTickCount64() + 1200;
                skipHeavyApply   = true;
            }

            if (skinManager->MusicKit.id > 0)
                mem.Write<uint16_t>(inventoryServices + Offsets::m_unMusicID, skinManager->MusicKit.id);

            bool ShouldUpdate = false;
            const std::vector<uintptr_t> weapons = GetWeapons(localPlayer);
            if (weapons.empty()) { Sleep(200); continue; }

            // CRASH GUARD: valida a lista ANTES de escrever qualquer coisa. Se os
            // ponteiros vierem de memoria invalida (pawn em transicao ao entrar na
            // partida), abortamos o ciclo inteiro — nenhuma escrita e feita.
            {
                const uintptr_t probe = weapons.front();
                const uint16_t probeDef = mem.Read<uint16_t>(
                    probe + Offsets::m_AttributeManager + Offsets::m_Item + Offsets::m_iItemDefinitionIndex);
                if (probe < 0x10000 || probeDef == 0xFFFF)
                { Sleep(500); continue; }
            }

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
                if (skipHeavyApply) break; // transicao de arma em andamento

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
                        mem.Read<CPtrGameVector>(item + Offsets::m_NetworkedDynamicAttributes + Offsets::m_Attributes);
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

                // SKIN FIX: escreve o CONJUNTO COMPLETO de fallbacks + identidade
                // (Xuid=0, AccountID=steamid, StatTrak=-1). Sem isso o CS2 trata o
                // ItemIDHigh=-1 como item invalido e descarta a skin (vanilla).
                WriteFullFallbacks(weapon, item, skin.Paint, 0.01f, 0);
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

                // Forca o jogo a recarregar o modelo da arma no proximo tick do
                // thread principal (substitui a chamada remota de
                // RegenerateWeaponSkins, que corrompia locks internos e fechava o
                // jogo na troca de arma).
                mem.Write<int32_t>(weapon + Offsets::m_nUnloadedModelIndex, -1);
                mem.Write<bool>(weapon + Offsets::m_bAttachmentDirty, true);
                ShouldUpdate = true;

                if (SkinChangerVerboseLogs())
                    std::cout << "[APPLY] wep=" << defIndex << " paint=" << skin.Paint
                              << " model=" << GetWeaponModelName(weapon) << "\n";
            }

            // DIAGNOSTICO: a cada ciclo forcado, mostra o estado REAL da arma em
            // memoria. Se "paint=" aparecer 0 ou "itemid" != -1, as escritas nao
            // pegaram; se "model=" continuar com "_vanilla", o jogo rejeitou a skin.
            // SKIN FIX: os logs [XRAY] agora saem SEMPRE quando uma aplicacao e
            // forcada — sao eles que mostram ao usuario POR QUE a skin continua
            // padrao no jogo (ex.: RegenerateWeaponSkins nunca resolvida).
            // EXT_CS2_SKIN_QUIET=1 para silenciar.
            if ((ShouldUpdate || ForceUpdate) && !SkinChangerQuietLogs())
            {
                for (const uintptr_t weapon : weapons)
                {
                    const uintptr_t itemX = weapon + Offsets::m_AttributeManager + Offsets::m_Item;
                    const uint16_t defX = mem.Read<uint16_t>(itemX + Offsets::m_iItemDefinitionIndex);
                    std::cout << "[XRAY] def=" << defX
                              << " paint=" << mem.Read<int32_t>(weapon + Offsets::m_nFallbackPaintKit)
                              << " wear=" << mem.Read<float>(weapon + Offsets::m_flFallbackWear)
                              << " itemid=" << (int32_t)mem.Read<uint32_t>(itemX + Offsets::m_iItemIDHigh)
                              << " acct=" << mem.Read<uint32_t>(itemX + Offsets::m_iAccountID)
                              << " model=" << GetWeaponModelName(weapon) << "\n";
                }
            }

            if ((ShouldUpdate || ForceUpdate) && !skipHeavyApply)
                UpdateWeapons(weapons);

            ForceUpdate = false;

            // Fim da janela de transicao da troca de arma: retoma o ciclo normal.
            if (skipHeavyApply && GetTickCount64() >= regenCooldownUntil)
                skipHeavyApply = false;

            if (ShouldUpdate)
                configManager->AutoSaveDebounced();
        }
        catch (...) { Sleep(1000); }
    }

    return 0;
}
