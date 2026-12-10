#include "../../../ext/mem.h"

#pragma once

// CRASH FIX: estas variaveis eram calculadas UMA UNICA VEZ na inicializacao
// global do programa. Se o injetor rodasse antes de cs2.exe existir, `client`
// ficava 0 para SEMPRE e toda leitura virava endereco invalido. Pior ainda:
// a lista de entidades do Source 2 fica em um BLOCO GLOBAL que muda a cada
// mapa/partida — armazenar `entitylist` uma vez deixava o ponteiro obsoleto ao
// entrar/sair de partida; ler por esse ponteiro velho devolvia lixo e as
// escritas seguintes caiaem em memoria aleatoria do heap do CS2 -> crash ao
// entrar na partida (exatamente o sintoma relatado). Agora tudo e resolvido
// fresquinho a cada chamada.
inline uintptr_t GetClientBase()
{
    static uintptr_t cached = 0;
    if (!cached)
        cached = mem.GetModuleBase(L"client.dll");
    if (!cached)
        cached = mem.GetModuleBase(L"client.dll"); // retry apos Connect()
    return cached;
}

// Ponteiro da CGameEntitySystem (dwGameEntitySystem) — relido a cada uso.
inline uintptr_t GetGameEntitySystem()
{
    const uintptr_t base = GetClientBase();
    if (!base) return 0;
    return mem.Read<uintptr_t>(base + Offsets::dwGameEntitySystem);
}

#define ChunkSize 512
#define ChunkArraySize 3
#define MaxEntities ChunkArraySize * ChunkSize

#define EntityIdentitySize 0x70

uintptr_t GetLocalPlayer()
{
    const uintptr_t base = GetClientBase();
    if (!base) return 0;
    return mem.Read<uintptr_t>(base + Offsets::dwLocalPlayerPawn);
}

uintptr_t GetLocalController()
{
    const uintptr_t base = GetClientBase();
    if (!base) return 0;
    return mem.Read<uintptr_t>(base + Offsets::dwLocalPlayerController);
}

inline uintptr_t GetEntityByHandle(const auto& handle)
{
    const uintptr_t entitysys = GetGameEntitySystem();
    if (!entitysys || entitysys < 0x10000 || entitysys > 0x7FFFFFFFFFFFULL)
        return 0; // nunca seguir ponteiro invalido

    const uintptr_t listentry = mem.Read<uintptr_t>(entitysys + 0x8 * ((handle & 0x7FFF) >> 9) + 0x10);
    if (!listentry || listentry < 0x10000 || listentry > 0x7FFFFFFFFFFFULL)
        return 0;
    return mem.Read<uintptr_t>(listentry + 0x70 * (handle & 0x1FF));
}

uint16_t GetEntityHandle(const uintptr_t ent)
{
    const uintptr_t indentity = mem.Read<uintptr_t>(ent);

	return mem.Read<uint16_t>(indentity + 0x10);
}