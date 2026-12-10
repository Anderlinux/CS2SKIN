#include <iostream>
#include <string>
#include <algorithm>
#include <cstring>
#include <vector>
#include <windows.h>
#include <dbghelp.h>
#include <winternl.h>

#include "mem.h"

#pragma comment(lib, "dbghelp.lib")

#pragma once

// RegenerateWeaponSkins — resolução em 3 camadas (da mais confiável para a mais
// frágil):
//   1. Símbolo público exportado pelo cs2.exe ("RegenerateWeaponSkins(void)").
//      A Valve mantém esse export entre updates, então sobrevive a mudanças de
//      código que quebram sigscans.
//   2. Sigscan (patterns legados) como fallback.
//   3. Validação do prólogo ANTES de qualquer patch de displacement: se o local
//      encontrado não começa com "sub rsp" (48 83 EC / 48 81 EC), NÃO patchamos
//      — escrever +0x52 num falso positivo corrompe código do jogo e causa
//      crash (o sintoma pode ser justamente "nada acontece / skin padrão").
namespace Sigs
{
    typedef NTSTATUS(WINAPI* NtQueryInformationProcessFn)(HANDLE, ULONG, PVOID, ULONG, PULONG);

    inline std::wstring GetProcessExePath(DWORD pid)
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

    // RVA -> file offset via headers PE da imagem em disco.
    inline bool RvaToFileOffset(const std::wstring& exePath, uint64_t rva, uint64_t& fileOff)
    {
        fileOff = 0;
        HANDLE hFile = CreateFileW(exePath.c_str(), GENERIC_READ,
            FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
        if (hFile == INVALID_HANDLE_VALUE) return false;

        bool ok = false;
        IMAGE_DOS_HEADER dos{};
        IMAGE_NT_HEADERS64 nt{};
        DWORD br = 0;
        if (ReadFile(hFile, &dos, sizeof(dos), &br, nullptr) && br == sizeof(dos) &&
            dos.e_magic == IMAGE_DOS_SIGNATURE &&
            SetFilePointer(hFile, dos.e_lfanew, nullptr, FILE_BEGIN) != INVALID_SET_FILE_POINTER &&
            ReadFile(hFile, &nt, sizeof(nt), &br, nullptr) && br == sizeof(nt) &&
            nt.Signature == IMAGE_NT_SIGNATURE)
        {
            IMAGE_SECTION_HEADER sec[16]{};
            const WORD nsec = nt.FileHeader.NumberOfSections <= 16 ? nt.FileHeader.NumberOfSections : 16;
            SetFilePointer(hFile, dos.e_lfanew + (LONG)sizeof(nt), nullptr, FILE_BEGIN);
            if (ReadFile(hFile, sec, sizeof(IMAGE_SECTION_HEADER) * nsec, &br, nullptr))
            {
                for (WORD i = 0; i < nsec; ++i)
                {
                    const uint64_t vaBegin = sec[i].VirtualAddress;
                    const uint64_t vaEnd = vaBegin + sec[i].Misc.VirtualSize;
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

    // Base de cs2.exe no processo alvo, lida do PEB (Ldr.InMemoryOrderModuleList).
    inline uintptr_t FindTargetModuleBase(const wchar_t* moduleNameLower)
    {
        HMODULE self = LoadLibraryW(L"ntdll.dll");
        auto pNtQuery = self ? reinterpret_cast<NtQueryInformationProcessFn>(
            GetProcAddress(self, "NtQueryInformationProcess")) : nullptr;
        if (!pNtQuery) return 0;

        PROCESS_BASIC_INFORMATION pbi{};
        ULONG retLen = 0;
        if (pNtQuery(mem.hProcess, 0, &pbi, sizeof(pbi), &retLen) != 0 || !pbi.PebBaseAddress)
            return 0;

        const uintptr_t peb = reinterpret_cast<uintptr_t>(pbi.PebBaseAddress);
        const uintptr_t ldr = mem.Read<uintptr_t>(peb + 0x18);           // ProcessLoaderData
        const uintptr_t head = mem.Read<uintptr_t>(ldr + 0x20);          // InMemoryOrderModuleList.Flink
        uintptr_t cur = head;
        for (int i = 0; i < 512 && cur && cur != head; ++i)
        {
            const uintptr_t entry = cur - 0x10;                          // CONTAINING_RECORD
            const uintptr_t dllBase = mem.Read<uintptr_t>(entry + 0x30);  // DllBase
            const uintptr_t namePtr = mem.Read<uintptr_t>(entry + 0x48);  // FullDllName.Buffer
            const USHORT  nameLen = mem.Read<USHORT>(entry + 0x40);       // FullDllName.Length
            if (namePtr && nameLen && nameLen < 2048)
            {
                std::vector<wchar_t> nm(nameLen / 2 + 1, 0);
                SIZE_T rd = 0;
                if (ReadProcessMemory(mem.hProcess, reinterpret_cast<LPCVOID>(namePtr),
                        nm.data(), nameLen, &rd) && rd == nameLen)
                {
                    std::wstring wname(nm.data());
                    std::transform(wname.begin(), wname.end(), wname.begin(), ::towlower);
                    // Compara só o nome do arquivo (último segmento do caminho)
                    const size_t slash = wname.find_last_of(L"\\/");
                    const std::wstring leaf = (slash == std::wstring::npos) ? wname : wname.substr(slash + 1);
                    if (leaf == moduleNameLower)
                        return dllBase;
                }
            }
            cur = mem.Read<uintptr_t>(cur);
        }
        return 0;
    }

    inline bool HasValidPrologue(const uintptr_t func)
    {
        if (!func) return false;
        const uint8_t b0 = mem.Read<uint8_t>(func + 0);
        const uint8_t b1 = mem.Read<uint8_t>(func + 1);
        const uint8_t b2 = mem.Read<uint8_t>(func + 2);
        return (b0 == 0x48 && ((b1 == 0x83 || b1 == 0x81) && b2 == 0xEC)); // sub rsp, imm
    }

    // Camada 1: símbolo público exportado pelo cs2.exe.
    //
    // CORREÇÃO IMPORTANTE: o export "RegenerateWeaponSkins" do cs2.exe é um
    // *thunk* que só existe no módulo base (cs2.exe) — NÃO existe cópia em
    // client.dll. O código antigo convertia RVA -> offset de ARQUIVO e somava
    // em client.dll, apontando para dados aleatórios. Isso explica os logs
    // "[SIG] Found RegenerateWeaponSkins (primary)" (sigscan falso) seguidos
    // de nada acontecer no jogo: a regeneração real nunca foi chamada no
    // endereço certo. Agora usamos diretamente VA(cs2Base + rva), validando o
    // prólogo na MEMÓRIA do próprio cs2.exe via ReadProcessMemory.
    inline uintptr_t FindRegenBySymbols()
    {
        const std::wstring exePath = GetProcessExePath(mem.processId);
        if (exePath.empty()) return 0;

        SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
        // SymInitialize espera string ANSI; converte o caminho wide -> UTF-8.
        std::string exePathA;
        {
            const int need = WideCharToMultiByte(CP_UTF8, 0, exePath.c_str(), (int)exePath.size(), nullptr, 0, nullptr, nullptr);
            exePathA.resize(need > 0 ? need : 0);
            if (need > 0)
                WideCharToMultiByte(CP_UTF8, 0, exePath.c_str(), (int)exePath.size(), exePathA.data(), need, nullptr, nullptr);
        }
        if (!SymInitialize(mem.hProcess, exePathA.c_str(), TRUE))
            return 0;

        uintptr_t result = 0;
        // SYMBOL_INFOW.Name e um buffer de tamanho variavel no FINAL da struct:
        // alocamos uma unica regiao contigua (struct + area de nome) para que
        // SymFromNameW escreva o nome sem estourar nenhuma variavel local.
        constexpr DWORD kMaxNameLen = 255;
        constexpr size_t kNameAreaBytes = (kMaxNameLen + 1) * sizeof(wchar_t);
        alignas(void*) std::vector<uint8_t> symBlob(sizeof(SYMBOL_INFOW) + kNameAreaBytes, 0);
        auto* pSym = reinterpret_cast<PSYMBOL_INFOW>(symBlob.data());
        pSym->SizeOfStruct = sizeof(SYMBOL_INFO); // ANSI (dbghelp usa isto p/ layout interno)
        pSym->MaxNameLen   = kMaxNameLen;

        if (SymFromNameW(mem.hProcess, L"RegenerateWeaponSkins", pSym))
        {
            const uintptr_t cs2Base = FindTargetModuleBase(L"cs2.exe");
            if (cs2Base && pSym->Address > cs2Base)
            {
                const uint64_t rva = static_cast<uint64_t>(pSym->Address) - cs2Base;
                // Le direto da memória do alvo (VA real do thunk em cs2.exe).
                uint8_t bytes[3]{};
                SIZE_T rd = 0;
                if (ReadProcessMemory(mem.hProcess, reinterpret_cast<LPCVOID>(pSym->Address),
                                      bytes, sizeof(bytes), &rd) && rd == sizeof(bytes))
                {
                    const bool prologueOk =
                        (bytes[0] == 0x48 && (bytes[1] == 0x83 || bytes[1] == 0x81) && bytes[2] == 0xEC);
                    const bool jmpThunk = (bytes[0] == 0xFF && bytes[1] == 0x25); // jmp [rip+disp32]
                    if (prologueOk || jmpThunk)
                    {
                        uintptr_t addr = static_cast<uintptr_t>(pSym->Address);
                        if (jmpThunk)
                        {
                            // Thunk de import: resolve o alvo do jmp [rip+disp32].
                            const int32_t disp = [&]{
                                int32_t d = 0;
                                SIZE_T r2 = 0;
                                ReadProcessMemory(mem.hProcess,
                                    reinterpret_cast<LPCVOID>(addr + 2), &d, sizeof(d), &r2);
                                return r2 == sizeof(d) ? d : 0;
                            }();
                            uintptr_t ptrSlot = addr + 6 + static_cast<uintptr_t>(static_cast<int64_t>(disp));
                            const uintptr_t target = mem.Read<uintptr_t>(ptrSlot);
                            if (target > 0x10000 && target < 0x7FFFFFFFFFFFULL)
                                addr = target;
                        }
                        result = addr;
                        std::cout << "[SIG] RegenerateWeaponSkins via SIMBOLO @ cs2.exe+0x"
                                  << std::hex << rva << std::dec
                                  << " (VA 0x" << std::hex << result << std::dec << ")\n";
                    }
                    else
                    {
                        std::cerr << "[SIG] simbolo resolveu mas prologo inesperado ("
                                  << std::hex << (int)bytes[0] << " " << (int)bytes[1]
                                  << " " << (int)bytes[2] << std::dec << ") - descartado\n";
                    }
                }
            }
        }

        SymCleanup(mem.hProcess);
        return result;
    }

    // Camada 2: sigscans legados.
    inline uintptr_t FindRegenerateWeaponSkins()
    {
        // Prioridade máxima: símbolo exportado (sobrevive a updates do jogo)
        uintptr_t addr = FindRegenBySymbols();
        if (addr) return addr;

        struct Candidate { const char* pat; const char* label; };
        static const Candidate candidates[] = {
            { "48 83 EC ? E8 ? ? ? ? 48 85 C0 0F 84 ? ? ? ? 48 8B 10", "primary" },
            { "48 89 5C 24 ? 57 48 83 EC ? 48 8B D9 E8 ? ? ? ? 48 85 C0", "alternative 1" },
            { "40 53 48 83 EC ? 48 8B D9 E8 ? ? ? ? 48 85 C0 74 ? 48 8B 10", "alternative 2" },
        };

        for (const auto& c : candidates)
        {
            uintptr_t a = mem.SigScan(L"client.dll", c.pat);
            if (!a) continue;

            // Camada 3: valida o prólogo antes de aceitar. Patterns com ~40% de
            // wildcards casam em funções erradas após updates — patchar essas
            // áreas corrompe o jogo. Rejeitamos falsos positivos aqui.
            if (HasValidPrologue(a))
            {
                std::cout << "[SIG] Found RegenerateWeaponSkins (" << c.label << ")\n";
                return a;
            }
            std::cerr << "[SIG] " << c.label << " casou mas prologo invalido (falso positivo?) - ignorando\n";
        }

        std::cerr << "[SIG] Failed to find RegenerateWeaponSkins with any pattern!\n";
        return 0;
    }

    inline uintptr_t ResolveRegenerateWeaponSkins()
    {
        return FindRegenerateWeaponSkins();
    }

    // ATENÇÃO: este inicializador global roda na construção de `mem` (ordem de
    // tradução: offsets.h -> mem.h -> sigs.h). Se cs2.exe ainda não estiver
    // aberto, o scan retorna 0 — main.cpp re-resolve após o Connect().
    const auto RegenerateWeaponSkins = ResolveRegenerateWeaponSkins();
}
