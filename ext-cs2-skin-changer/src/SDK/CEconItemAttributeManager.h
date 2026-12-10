#include <iostream>
#include <vector>
#include <unordered_set>
#include <mutex>

#include "../../ext/skindb.h"

// CRASH FIX: registro de blocos que NOS alocamos no CS2 via VirtualAllocEx.
// O Remove() antigo chamava VirtualFreeEx em QUALQUER ponteiro lido da lista de
// atributos — inclusive ponteiros do heap interno do jogo. Isso liberava/regava
// memoria que nao era nossa e corrompia o processo (crash ao entrar na partida).
inline std::unordered_set<uintptr_t>& OwnedBlocks()
{
	static std::unordered_set<uintptr_t> s;
	return s;
}
inline std::mutex& OwnedBlocksMutex()
{
	static std::mutex m;
	return m;
}

#pragma once

class CPtrGameVector
{
public:
	uint64_t size;
	uintptr_t ptr;
};

class CEconItemAttribute
{
public:
	uintptr_t vtable; //0x0000
	uintptr_t owner; //0x0008
	char pad_0010[32]; //0x0010
	uint16_t defIndex; //0x0030
	char pad_0032[2]; //0x0032
	float value; //0x0034
	float initValue; //0x0038
	int32_t refundableCurrency; //0x003C
	bool setBonus; //0x0040
	char pad_0041[7]; //0x0041
}; //Size: 0x0048

enum ItemAttributeDefinitions
{
	Default = 0,
	Paint = 6,
	Pattern = 7,
	Wear = 8,
};

#define MaxEconItemAttributeManager 10
class CEconItemAttributeManager
{
private:
	template <typename T>
	CEconItemAttribute Make(const uint16_t def, const T value)
	{
		float fValue = (float)value;

		CEconItemAttribute attribute;
		attribute.defIndex = def;
		attribute.initValue = fValue;
		attribute.value = fValue;

		return attribute;
	}

public:
	uint8_t GetSize(const uintptr_t AttributeList)
	{
		return mem.Read<uint64_t>(AttributeList + Offsets::m_Attributes);
	}

	void Create(const uintptr_t item, const SkinInfo_t skin)
	{
		std::vector<CEconItemAttribute> attributes;

		if (skin.Paint)
		{
			attributes.push_back(Make(ItemAttributeDefinitions::Paint, skin.Paint));
			attributes.push_back(Make(ItemAttributeDefinitions::Pattern, 0));
			attributes.push_back(Make(ItemAttributeDefinitions::Wear, 0.01f));
		}

		if (attributes.empty())
			return;

		// Remove existing attributes first so we can always re-apply
		Remove(item);

		// Verify cleanup succeeded
		const CPtrGameVector preAttributes = mem.Read<CPtrGameVector>(item + Offsets::m_NetworkedDynamicAttributes + Offsets::m_Attributes);
		if (preAttributes.size || preAttributes.ptr)
			return;
		
		// BUGFIX: Allocate() sem endereco pode falhar (VirtualAllocEx retorna NULL)
		// quando nao ha regiao livre no padrao; sem bloco a lista de atributos
		// nunca era instalada e o CS2 seguia renderizando a skin padrao.
		// Fallback: tenta regioes proximas a client.dll (256MB abaixo/acima).
		uintptr_t memBlock = mem.Allocate();
		if (!memBlock)
		{
			const uintptr_t base = mem.GetModuleBase(L"client.dll");
			for (int i = 1; i <= 8 && !memBlock; ++i)
			{
				memBlock = mem.Allocate(base + static_cast<uintptr_t>(i) * 0x10000000ULL);
				if (!memBlock)
					memBlock = mem.Allocate(base - static_cast<uintptr_t>(i) * 0x10000000ULL);
			}
		}
		if (!memBlock)
			return; // sem memoria alocada, nada a instalar
		{
			std::lock_guard<std::mutex> lk(OwnedBlocksMutex());
			OwnedBlocks().insert(memBlock); // marca como nosso p/ poder liberar depois
		}

		for (uint8_t i = 0; i < attributes.size(); i++)
			mem.Write<CEconItemAttribute>(memBlock + (i * sizeof(CEconItemAttribute)), attributes[i]);

		CPtrGameVector Attributes;
		Attributes.size = attributes.size();
		Attributes.ptr = memBlock;

		mem.Write<CPtrGameVector>(item + Offsets::m_NetworkedDynamicAttributes + Offsets::m_Attributes, Attributes);
	}

	void Remove(const uintptr_t item)
	{
		const uintptr_t AttributeList = item + Offsets::m_NetworkedDynamicAttributes + Offsets::m_Attributes;
		const CPtrGameVector attributes = mem.Read<CPtrGameVector>(AttributeList);
		if (!attributes.size)
			return;

		// So libera o bloco se ele foi alocado POR NOS (ver OwnedBlocks()).
		// Ponteiros do heap do jogo nunca passam por VirtualFreeEx.
		bool owned = false;
		{
			std::lock_guard<std::mutex> lk(OwnedBlocksMutex());
			auto it = OwnedBlocks().find(attributes.ptr);
			if (it != OwnedBlocks().end()) { owned = true; OwnedBlocks().erase(it); }
		}

		mem.Write<CPtrGameVector>(AttributeList, CPtrGameVector());

		if (owned)
			mem.Free(attributes.ptr);
	}
};
CEconItemAttributeManager econItemAttributeManager;