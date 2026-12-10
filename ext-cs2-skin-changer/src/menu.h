#pragma once
#include "SDK/weapon/C_EconEntity.h"
#include "../ext/skindb.h"
#include "window/window.hpp"
#include "ui_engine.hpp"
#include "StateSync.hpp"
#include "config.h"
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <utility>
#include <vector>

static WeaponsEnum CurrentWeaponDef = WeaponsEnum::none;
static int selectedSkinIndex = 0;
static int selectedKnifeIndex = 0;
static int selectedKnifeSkinIndex = 0;
static int selectedMusicKitIndex = 0;
static char searchBuffer[128] = "";

void UpdateSearchInput() {
}

void SyncKnifeUiState()
{
    SkinInfo_t currentKnifeSkin = skinManager->GetSkin(WeaponsEnum::CtKnife);
    if (!currentKnifeSkin.Paint)
        currentKnifeSkin = skinManager->GetSkin(WeaponsEnum::Tknife);

    selectedKnifeSkinIndex = 0;
    if (currentKnifeSkin.Paint) {
        std::string filterName = Knifes[selectedKnifeIndex].name;
        std::vector<SkinInfo_t> filteredSkins;
        filteredSkins.push_back(SkinInfo_t{ 0, false, "Vanilla", WeaponsEnum::none, 1 });
        for (const auto& skin : skindb->GetKnifeSkins()) {
            if (skin.name.find(filterName) == std::string::npos) continue;
            filteredSkins.push_back(skin);
        }
        for (int i = 0; i < (int)filteredSkins.size(); i++) {
            if (filteredSkins[i].Paint == currentKnifeSkin.Paint) {
                selectedKnifeSkinIndex = i;
                break;
            }
        }
    }
}

void SyncSelectedKnifeIndexFromKnifeDef()
{
    if (skinManager->Knife.defIndex == 0)
        return;

    for (int i = 0; i < (int)Knifes.size(); i++) {
        if (Knifes[i].defIndex == skinManager->Knife.defIndex) {
            selectedKnifeIndex = i;
            return;
        }
    }
}

void SyncSelectedKnifeSkinIndexFromCurrentKnife()
{
    if (selectedKnifeIndex < 0 || selectedKnifeIndex >= (int)Knifes.size())
        return;

    SkinInfo_t currentKnifeSkin = skinManager->GetSkin(WeaponsEnum::CtKnife);
    if (!currentKnifeSkin.Paint)
        currentKnifeSkin = skinManager->GetSkin(WeaponsEnum::Tknife);

    const std::string filterName = Knifes[selectedKnifeIndex].name;

    std::vector<SkinInfo_t> filteredSkins;
    filteredSkins.push_back(SkinInfo_t{ 0, false, "Vanilla", WeaponsEnum::none, 1 });
    for (const auto& skin : skindb->GetKnifeSkins()) {
        if (skin.name.find(filterName) == std::string::npos) continue;
        filteredSkins.push_back(skin);
    }

    selectedKnifeSkinIndex = 0;
    for (int i = 0; i < (int)filteredSkins.size(); i++) {
        if (filteredSkins[i].Paint == currentKnifeSkin.Paint) {
            selectedKnifeSkinIndex = i;
            break;
        }
    }
}

// ═══════════════════════════════════════════════════════════════════════════
// Lista COMPLETA de armas (todas as categorias, incluindo Zeus / Knife Classic)
// ═══════════════════════════════════════════════════════════════════════════
struct WeaponEntry {
    const char* name;
    WeaponsEnum def;
    const char* category;
};

static const std::vector<WeaponEntry> WeaponList = {
    // Rifles
    {"AK-47",         WeaponsEnum::Ak47,          "Rifles"},
    {"M4A4",          WeaponsEnum::M4A4,          "Rifles"},
    {"M4A1-S",        WeaponsEnum::M4A1Silencer,  "Rifles"},
    {"AWP",           WeaponsEnum::Awp,           "Rifles"},
    {"AUG",           WeaponsEnum::Aug,           "Rifles"},
    {"SG 553",        WeaponsEnum::Sg556,         "Rifles"},
    {"FAMAS",         WeaponsEnum::Famas,         "Rifles"},
    {"Galil AR",      WeaponsEnum::Galil,         "Rifles"},
    {"SSG 08",        WeaponsEnum::Ssg08,         "Rifles"},
    {"SCAR-20",       WeaponsEnum::Scar20,        "Rifles"},
    {"G3SG1",         WeaponsEnum::G3Sg1,         "Rifles"},
    // Pistols
    {"Desert Eagle",  WeaponsEnum::Deagle,        "Pistols"},
    {"USP-S",         WeaponsEnum::UspS,          "Pistols"},
    {"Glock-18",      WeaponsEnum::Glock,         "Pistols"},
    {"P2000",         WeaponsEnum::P200,          "Pistols"},
    {"P250",          WeaponsEnum::p250,          "Pistols"},
    {"Five-SeveN",    WeaponsEnum::FiveSeven,     "Pistols"},
    {"Tec-9",         WeaponsEnum::Tec9,          "Pistols"},
    {"CZ75-Auto",     WeaponsEnum::Cz65A,         "Pistols"},
    {"Dual Berettas", WeaponsEnum::Elite,         "Pistols"},
    {"R8 Revolver",   WeaponsEnum::Revolver,      "Pistols"},
    // SMGs
    {"MP9",           WeaponsEnum::Mp9,           "SMGs"},
    {"MAC-10",        WeaponsEnum::Mac10,         "SMGs"},
    {"MP7",           WeaponsEnum::Mp7,           "SMGs"},
    {"MP5-SD",        WeaponsEnum::Mp5SD,         "SMGs"},
    {"P90",           WeaponsEnum::P90,           "SMGs"},
    {"PP-Bizon",      WeaponsEnum::Bizon,         "SMGs"},
    {"UMP-45",        WeaponsEnum::Ump45,         "SMGs"},
    // Heavy
    {"Nova",          WeaponsEnum::Nova,          "Heavy"},
    {"XM1014",        WeaponsEnum::Xm1014,        "Heavy"},
    {"MAG-7",         WeaponsEnum::Mag7,          "Heavy"},
    {"Sawed-Off",     WeaponsEnum::Sawedoof,      "Heavy"},
    {"M249",          WeaponsEnum::M249,          "Heavy"},
    {"Negev",         WeaponsEnum::Negev,         "Heavy"},
    // Gadgets / Melee
    {"Zeus x27",      WeaponsEnum::Zeus,          "Gadgets"},
    {"Knife (CT/T)",  WeaponsEnum::CtKnife,       "Melee"},
};

static int selectedWeaponListIdx = 0;

// Navegação entre abas: a aba Home pode forçar a troca para Weapons com uma
// arma específica pré-selecionada (clique num card de arma).
static int pendingTab = -1;
static WeaponsEnum forceWeaponOverride = WeaponsEnum::none;

// Forward declaration — RenderWeaponTab delega facas para cá.
void RenderKnifeTab(float x, float y, float w, float h);

// Nome amigável de uma WeaponsEnum (para a aba Home / cards de status)
static std::string GetWeaponDisplayName(WeaponsEnum def)
{
    for (const auto& wep : WeaponList)
        if (wep.def == def) return wep.name;
    auto it = KnifeNames.find(static_cast<uint16_t>(def));
    if (it != KnifeNames.end()) return it->second;
    return "Weapon #" + std::to_string((int)def);
}

// ═══════════════════════════════════════════════════════════════════════════
// ABA PRINCIPAL (Home): mostra TODAS as armas com a skin selecionada nelas,
// mais um card destaque da arma atual (ativa na mão).
// ═══════════════════════════════════════════════════════════════════════════
static void DrawStatusCard(const float cx, const float cy, const float cw, const float ch,
                           const std::string& title, const std::string& subtitle,
                           const std::string& imageUrl, const int rarity,
                           const bool online)
{
    SC_GUI::DrawFilledRoundedRect(cx, cy, cw, ch, 10, SC_GUI::currentTheme.contentBg);

    // Faixa de raridade no topo
    static const Color rarityColors[] = {
        Color(255, 176, 198, 245), // Consumer
        Color(255, 104, 163, 250), // Industrial
        Color(255, 83, 102, 230),  // Mil-Spec
        Color(255, 135, 79, 240),  // Restricted
        Color(255, 175, 58, 240),  // Classified
        Color(255, 100, 20, 200),  // Covert
        Color(255, 255, 136, 0),   // Contraband/Knife gold
    };
    const Color rc = rarityColors[(rarity >= 1 && rarity <= 7) ? (rarity - 1) : 2];
    SC_GUI::DrawFilledRoundedRect(cx, cy, cw, 4, 2, rc);

    // Imagem da skin (se houver) centralizada no topo do card
    constexpr float imgH = 110.0f;
    Gdiplus::Image* img = nullptr;
    if (!imageUrl.empty())
        img = SC_GUI::TextureCache.Get(title, imageUrl, configManager->diskCacheEnabled);

    if (img) {
        const float iw = (float)img->GetWidth(), ih = (float)img->GetHeight();
        float maxW = cw - 24, maxH = imgH - 16;
        float ratio = (std::min)(maxW / iw, maxH / ih);
        if (ratio > 1.0f) ratio = 1.0f;
        const float dw = iw * ratio, dh = ih * ratio;
        SC_GUI::gfx->DrawImage(img,
            (INT)(cx + (cw - dw) / 2), (INT)(cy + 12 + (maxH - dh) / 2),
            (INT)dw, (INT)dh);
    } else {
        SC_GUI::DrawStringA("?", cx + cw / 2, cy + 12 + imgH / 2 - 14,
            SC_GUI::currentTheme.textDim, SC_GUI::titleFont, true);
    }

    // Textos
    SC_GUI::DrawStringA(title,    cx + 14, cy + imgH + 18, SC_GUI::currentTheme.text,    SC_GUI::mainFont, false);
    SC_GUI::DrawStringA(subtitle, cx + 14, cy + imgH + 40, rc,                            SC_GUI::mainFont, false);

    // Indicador de status (aplicado / aguardando)
    const Color dotCol = online ? Color(255, 90, 220, 110) : Color(255, 230, 170, 60);
    SC_GUI::DrawFilledRoundedRect(cx + cw - 22, cy + 14, 10, 10, 5, dotCol);
    SC_GUI::DrawStringA(online ? "active" : "pending", cx + cw - 16, cy + 30,
        SC_GUI::currentTheme.textDim, SC_GUI::mainFont, false);
}

void RenderHomeTab(float x, float y, float w, float h)
{
    float curY = y + 16;

    SC_GUI::DrawStringA("Principal", x + 20, curY, SC_GUI::currentTheme.text, SC_GUI::titleFont, false);
    curY += 40;

    const bool hasActive = (CurrentWeaponDef != WeaponsEnum::none);

    // ── Card destaque: arma atual em mãos + skin selecionada nela ──────────
    {
        const float cardW = w - 40;
        const float cardH = 150;
        SC_GUI::DrawFilledRoundedRect(x + 20, curY, cardW, cardH, 10, SC_GUI::currentTheme.sidebarBg);
        SC_GUI::DrawStrokeRoundedRect(x + 20, curY, cardW, cardH, 10, SC_GUI::currentTheme.border, 1.0f);

        if (hasActive) {
            const SkinInfo_t sel = skinManager->GetSkin(CurrentWeaponDef);
            const std::string wname = GetWeaponDisplayName(CurrentWeaponDef);

            SC_GUI::DrawStringA("Arma atual", x + 36, curY + 14, SC_GUI::currentTheme.textDim, SC_GUI::mainFont, false);
            SC_GUI::DrawStringA(wname,        x + 36, curY + 36, SC_GUI::currentTheme.text,     SC_GUI::titleFont, false);

            const bool hasSkin = (sel.Paint != 0);
            SC_GUI::DrawStringA(hasSkin ? ("Skin: " + sel.name) : "Skin: Padrao (Vanilla)",
                x + 36, curY + 78, hasSkin ? SC_GUI::currentTheme.accent : SC_GUI::currentTheme.textDim,
                SC_GUI::mainFont, false);

            // Mini-preview da imagem da skin selecionada
            if (hasSkin && !sel.image_url.empty()) {
                if (Gdiplus::Image* img = SC_GUI::TextureCache.Get(sel.name, sel.image_url, configManager->diskCacheEnabled)) {
                    const float iw = (float)img->GetWidth(), ih = (float)img->GetHeight();
                    float ratio = (std::min)((cardW * 0.35f) / iw, (cardH - 30) / ih);
                    if (ratio > 1.0f) ratio = 1.0f;
                    const float dw = iw * ratio, dh = ih * ratio;
                    SC_GUI::gfx->DrawImage(img,
                        (INT)(x + 20 + cardW - dw - 20), (INT)(curY + (cardH - dh) / 2),
                        (INT)dw, (INT)dh);
                }
            }
        } else {
            SC_GUI::DrawStringA("Nenhuma arma em maos", x + 36, curY + 36,
                SC_GUI::currentTheme.text, SC_GUI::titleFont, false);
            SC_GUI::DrawStringA("Entre em partida e pegue uma arma - as skins ja selecionadas\nserao aplicadas automaticamente.",
                x + 36, curY + 80, SC_GUI::currentTheme.textDim, SC_GUI::mainFont, false);
        }
        curY += cardH + 16;
    }

    // ── Status geral do skin changer ───────────────────────────────────────
    {
        int appliedCount = 0;
        for (const auto& s : skinManager->Skins)
            if (s.Paint != 0) appliedCount++;

        std::string status = "Skins selecionadas: " + std::to_string(appliedCount) +
                             "   |   Banco de skins: " + (skindb->IsReady() ? "carregado" : "carregando...") +
                             "   |   INSERT abre/fecha o menu";
        SC_GUI::DrawStringA(status, x + 20, curY + 6, SC_GUI::currentTheme.textDim, SC_GUI::mainFont, false);
        curY += 34;
    }

    // ── Grade: TODAS as armas com a skin selecionada em cada uma ───────────
    SC_GUI::DrawStringA("Todas as armas - skin selecionada", x + 20, curY + 4,
        SC_GUI::currentTheme.text, SC_GUI::mainFont, false);
    curY += 30;

    const float cardW = 178, cardH = 190, gap = 12;
    int cols = (int)((w - 40) / (cardW + gap));
    if (cols < 1) cols = 1;

    static float homeScroll = 0.0f;
    const float viewY = curY;
    const float viewH = (y + h) - viewY - 10;
    const int n = (int)WeaponList.size();
    const float contentH = ((n + cols - 1) / cols) * (cardH + gap);

    if (SC_GUI::Input.mousePos.x >= x && SC_GUI::Input.mousePos.x <= x + w &&
        SC_GUI::Input.mousePos.y >= viewY && SC_GUI::Input.mousePos.y <= viewY + viewH) {
        homeScroll += SC_GUI::Input.scrollDelta * 0.5f;
    }
    if (homeScroll > 0) homeScroll = 0;
    float minScroll = -(contentH - viewH + gap);
    if (minScroll > 0) minScroll = 0;
    if (homeScroll < minScroll) homeScroll = minScroll;

    SC_GUI::SetClip(x, viewY, w, viewH);
    for (int i = 0; i < n; i++) {
        const float cx = x + 20 + (i % cols) * (cardW + gap);
        const float cy = viewY + homeScroll + (i / cols) * (cardH + gap);
        if (cy + cardH < viewY || cy > viewY + viewH) continue;

        const WeaponsEnum def = WeaponList[i].def;
        const SkinInfo_t sel = skinManager->GetSkin(def);
        const bool hasSkin = (sel.Paint != 0);

        DrawStatusCard(cx, cy, cardW, cardH,
            WeaponList[i].name,
            hasSkin ? sel.name : "Padrao (Vanilla)",
            hasSkin ? sel.image_url : "",
            hasSkin ? sel.rarity : 0,
            hasSkin);

        // Clique no card -> pula direto para a grade de skins dessa arma
        const bool hovered = (SC_GUI::Input.mousePos.x >= cx && SC_GUI::Input.mousePos.x <= cx + cardW &&
                              SC_GUI::Input.mousePos.y >= cy && SC_GUI::Input.mousePos.y <= cy + cardH);
        if (hovered && SC_GUI::Input.leftClicked) {
            selectedWeaponListIdx = i;
            pendingTab = 0;          // força a aba Weapons no proximo frame
            forceWeaponOverride = def;
        }
    }
    SC_GUI::ResetClip();

    if (contentH > viewH) {
        float ratio = viewH / contentH;
        float barH = viewH * ratio;
        float barY = viewY + (-homeScroll / contentH) * viewH;
        SC_GUI::DrawRoundedRect(x + w - 8, barY, 4, barH, 2, Color(255, 100, 100, 100));
    }
}

// ═══════════════════════════════════════════════════════════════════════════
// ABA WEAPONS: seletor de arma (sidebar interna) + grade de skins clicável.
// A seleção é SEMPRE gravada para a arma EXIBIDA no grid (bugfix: antes o
// clique usava a arma em mãos, o que gravava a skin na arma errada quando o
// usuário navegava por outra arma no menu).
// ═══════════════════════════════════════════════════════════════════════════
void RenderWeaponTab(float x, float y, float w, float h)
{
    float listW = 170.0f;
    float gridX = x + listW;
    float gridY = y;
    float gridW = w - listW;
    float gridH = h;

    // ── Sidebar interna: lista completa de armas ──────────────────────────
    static float listScroll = 0.0f;
    const float itemH = 34.0f;
    const float listContentH = (int)WeaponList.size() * itemH;

    if (SC_GUI::Input.mousePos.x >= x && SC_GUI::Input.mousePos.x <= x + listW &&
        SC_GUI::Input.mousePos.y >= y && SC_GUI::Input.mousePos.y <= y + h) {
        listScroll += SC_GUI::Input.scrollDelta * 0.3f;
    }
    if (listScroll > 0) listScroll = 0;
    if (listScroll < -(listContentH - h)) listScroll = -(listContentH - h);
    if (listContentH < h) listScroll = 0;

    SC_GUI::SetClip(x, y, listW, h);
    const char* lastCategory = "";
    for (int i = 0; i < (int)WeaponList.size(); i++) {
        const float iy = y + 8 + listScroll + i * itemH;
        if (iy + itemH < y || iy > y + h) continue;

        // Cabeçalho de categoria (desenhado acima do primeiro item do grupo)
        if (strcmp(lastCategory, WeaponList[i].category) != 0) {
            lastCategory = WeaponList[i].category;
            SC_GUI::DrawStringA(WeaponList[i].category, x + 10, iy - 4,
                SC_GUI::currentTheme.textDim, SC_GUI::mainFont, false);
        }

        bool active = (selectedWeaponListIdx == i);
        if (SC_GUI::Button("wlist_" + std::to_string(i), WeaponList[i].name,
                           x + 6, iy, listW - 12, itemH - 4, active)) {
            selectedWeaponListIdx = i;
        }
    }
    SC_GUI::ResetClip();
    SC_GUI::DrawRect(x + listW - 1, y, 1, h, SC_GUI::currentTheme.separator);

    // ── Arma exibida no grid ───────────────────────────────────────────────
    WeaponsEnum displayDef = WeaponList[selectedWeaponListIdx].def;
    if (forceWeaponOverride != WeaponsEnum::none) {
        displayDef = forceWeaponOverride;
        // sincroniza o indice da sidebar com a arma escolhida na Home
        for (int i = 0; i < (int)WeaponList.size(); i++)
            if (WeaponList[i].def == displayDef) { selectedWeaponListIdx = i; break; }
        forceWeaponOverride = WeaponsEnum::none; // consome o override
    }

    // Highlight automático: quando o jogador pega uma arma listada, o grid
    // segue a arma em mãos (sem sobrescrever navegação manual fora de partida)
    static WeaponsEnum lastAutoFollow = WeaponsEnum::none;
    if (CurrentWeaponDef != WeaponsEnum::none && CurrentWeaponDef != lastAutoFollow) {
        lastAutoFollow = CurrentWeaponDef;
        for (int i = 0; i < (int)WeaponList.size(); i++) {
            if (WeaponList[i].def == CurrentWeaponDef) {
                selectedWeaponListIdx = i;
                displayDef = CurrentWeaponDef;
                break;
            }
        }
    }
    if (CurrentWeaponDef == WeaponsEnum::none)
        lastAutoFollow = WeaponsEnum::none;

    // Se a arma exibida é uma faca, delega para a aba de facas (que possui o
    // ciclo de aplicação próprio) em vez de mostrar grade vazia.
    if (displayDef == WeaponsEnum::CtKnife || displayDef == WeaponsEnum::Tknife) {
        SC_GUI::DrawStringA("Facas: use a aba Knives", gridX + 14, gridY + 18,
            SC_GUI::currentTheme.textDim, SC_GUI::mainFont, false);
        RenderKnifeTab(gridX, gridY + 44, gridW, gridH - 44);
        return;
    }

    const std::string displayName = WeaponList[selectedWeaponListIdx].name;
    const bool isActiveHere = (CurrentWeaponDef == displayDef);

    SC_GUI::DrawStringA(displayName, gridX + 14, gridY + 14,
        SC_GUI::currentTheme.text, SC_GUI::titleFont, false);
    SC_GUI::DrawStringA(isActiveHere ? "(em maos)" : "(fora de maos - aplica ao pegar)",
        gridX + 14 + (float)displayName.size() * 13.0f + 16, gridY + 24,
        isActiveHere ? Color(255, 90, 220, 110) : SC_GUI::currentTheme.textDim,
        SC_GUI::mainFont, false);

    SC_GUI::TextInput("search_wep", searchBuffer, 128,
        gridX + 14, gridY + 52, gridW - 120, 30, "Search Skins...");

    float viewX = gridX;
    float viewY = gridY + 92;
    float viewW = gridW;
    float viewH = gridH - 92;

    float itemW = 140; float itemH2 = 160; float pad = 12;
    int cols = (int)((viewW - 20) / (itemW + pad));
    if (cols < 1) cols = 1;

    static float scrollY = 0.0f;
    static WeaponsEnum lastWeaponDef = WeaponsEnum::none;
    static bool lastDbReady = false;

    const bool dbReady = skindb->IsReady();
    if (dbReady && !lastDbReady)
    {
        scrollY = 0.0f;
        lastWeaponDef = WeaponsEnum::none; // força reload das skins
    }
    lastDbReady = dbReady;

    if (lastWeaponDef != displayDef) {
        scrollY = 0.0f;
        lastWeaponDef = displayDef;
    }

    if (SC_GUI::Input.mousePos.x >= viewX && SC_GUI::Input.mousePos.x <= viewX + viewW &&
        SC_GUI::Input.mousePos.y >= viewY && SC_GUI::Input.mousePos.y <= viewY + viewH) {
        scrollY += SC_GUI::Input.scrollDelta * 0.5f;
    }

    // Se o banco ainda não carregou, mostra mensagem de aguardo
    if (!skindb->IsReady())
    {
        SC_GUI::DrawStringA("Carregando banco de skins...",
            gridX + 14, gridY + 100, SC_GUI::currentTheme.textDim, SC_GUI::mainFont, false);
        return;
    }

    std::vector<SkinInfo_t> availableSkins = skindb->GetWeaponSkins(displayDef);

    std::sort(availableSkins.begin(), availableSkins.end(), [](const SkinInfo_t& a, const SkinInfo_t& b) {
        return a.rarity > b.rarity;
    });

    std::string query = searchBuffer;
    std::transform(query.begin(), query.end(), query.begin(), ::tolower);

    std::vector<int> filteredIndices;
    for (int i = 0; i < (int)availableSkins.size(); i++) {
        if (!query.empty()) {
            std::string name = availableSkins[i].name;
            std::transform(name.begin(), name.end(), name.begin(), ::tolower);
            if (name.find(query) == std::string::npos) continue;
        }
        filteredIndices.push_back(i);
    }

    int rows = ((int)filteredIndices.size() + cols - 1) / cols;
    float contentHeight = rows * (itemH2 + pad);

    float maxScroll = 0.0f;
    float minScroll = -(contentHeight - viewH + pad);
    if (minScroll > 0) minScroll = 0;
    if (scrollY > maxScroll) scrollY = maxScroll;
    if (scrollY < minScroll) scrollY = minScroll;

    SC_GUI::DrawStringA(std::to_string(filteredIndices.size()) + " skins",
        gridX + gridW - 80, gridY + 62, SC_GUI::currentTheme.textDim, SC_GUI::mainFont, false);

    SkinInfo_t currentSkin = skinManager->GetSkin(displayDef);
    int selIdxForDef = 0;
    for (int i = 0; i < (int)availableSkins.size(); i++) {
        if (availableSkins[i].Paint == currentSkin.Paint) { selIdxForDef = i; break; }
    }

    SC_GUI::SetClip(viewX, viewY, viewW, viewH);
    int displayIdx = 0;
    for (int idx : filteredIndices) {
        float cX = viewX + 10 + (displayIdx % cols) * (itemW + pad);
        float cY = viewY + scrollY + (displayIdx / cols) * (itemH2 + pad);

        if (cY + itemH2 < viewY || cY > viewY + viewH) { displayIdx++; continue; }

        bool selected = (selIdxForDef == idx);
        if (SC_GUI::SkinCard("wskin_" + std::to_string(displayDef) + "_" + availableSkins[idx].name,
                availableSkins[idx].name,
                availableSkins[idx].image_url, availableSkins[idx].rarity,
                cX, cY, itemW, itemH2, selected, configManager->diskCacheEnabled)) {

            // BUGFIX CRÍTICO: a seleção é gravada para a arma EXIBIDA no grid
            // (displayDef), nunca para a arma em mãos. Antes, navegar até a
            // skin da AWP enquanto segurava a AK gravava a skin na AK — a AWP
            // continuava "padrão" e parecia que clicar não fazia nada.
            if (availableSkins[idx].Paint != currentSkin.Paint) {
                SkinInfo_t s = availableSkins[idx];
                s.weaponType = displayDef;
                skinManager->AddSkin(s);
                RequestForceUpdate();
            }
        }
        displayIdx++;
    }

    SC_GUI::ResetClip();

    if (contentHeight > viewH) {
        float ratio = viewH / contentHeight;
        float barH = viewH * ratio;
        float barY = viewY + (-scrollY / contentHeight) * viewH;
        SC_GUI::DrawRoundedRect(gridX + gridW - 8, barY, 4, barH, 2, Color(255, 100, 100, 100));
    }
}

void RenderKnifeTab(float x, float y, float w, float h)
{
     // Smart Auto-Detect Logic
    int autoDetectedIndex = -1;
    auto it = KnifeNames.find(static_cast<uint16_t>(CurrentWeaponDef));
    if (it != KnifeNames.end()) {
        std::string knifeName = it->second;
        for (int i = 0; i < (int)Knifes.size(); i++) {
            if (Knifes[i].name.find(knifeName) != std::string::npos) {
                autoDetectedIndex = i; break;
            }
        }
    }

    if (selectedKnifeIndex < 0 || selectedKnifeIndex >= (int)Knifes.size())
        selectedKnifeIndex = 0;

    float curY = y + 20;

    SC_GUI::DrawStringA("Select Knife Type (Scroll to see more):", x + 20, curY, Color::White, SC_GUI::mainFont, false);
    curY += 25;

    if (autoDetectedIndex != -1)
        SC_GUI::DrawStringA("Detected: " + Knifes[autoDetectedIndex].name, x + 20, curY + 30, Color(255, 100, 255, 100), SC_GUI::titleFont, false);
    
    // Horizontal Scroll for Knives
    static float kScrollX = 0.0f;
    SC_GUI::SetClip(x, curY, w, 35);
    if (SC_GUI::Input.mousePos.y >= curY && SC_GUI::Input.mousePos.y <= curY + 35) {
         kScrollX += SC_GUI::Input.scrollDelta * 0.5f;
    }
    float kContentW = Knifes.size() * 85.0f;
    if (kScrollX > 0) kScrollX = 0;
    if (kScrollX < -(kContentW - w)) kScrollX = -(kContentW - w);

    for(int k=0; k<(int)Knifes.size(); k++) {
         if (SC_GUI::Button("k_model_" + std::to_string(k), Knifes[k].name, x + 20 + kScrollX + (k*85), curY, 80, 25, selectedKnifeIndex == k)) {
             selectedKnifeIndex = k;
             skinManager->Knife = Knifes[k];
             SyncSelectedKnifeSkinIndexFromCurrentKnife();
             RequestForceUpdate();
         }
    }
    SC_GUI::ResetClip();
    curY += 40;

    // Grid (Scrollable)
    std::string FilterName = Knifes[selectedKnifeIndex].name;
    const std::vector<SkinInfo_t> allKnifeSkins = skindb->GetKnifeSkins();
    std::vector<SkinInfo_t> filteredSkins;
    filteredSkins.push_back(SkinInfo_t{ 0, false, "Vanilla", WeaponsEnum::none, 1 }); // Default rarity
    
    for (const auto& skin : allKnifeSkins) {
        if (skin.name.find(FilterName) == std::string::npos) continue;
        filteredSkins.push_back(skin);
    }
    
    // Sort Knife Skins
    std::sort(filteredSkins.begin(), filteredSkins.end(), [](const SkinInfo_t& a, const SkinInfo_t& b) {
        return a.rarity > b.rarity;
    });

    // Draw Grid with Scroll
    static float kSkinScrollY = 0.0f;
    float viewY = curY;
    float viewH = (y + h) - viewY;
    float itemW = 140; float itemH = 160; float pad = 15;
    int cols = (int)((w - 40) / (itemW + pad));
    if (cols < 1) cols = 1;
    
    // Input for Knife Grid
    if (SC_GUI::Input.mousePos.y > viewY) {
         kSkinScrollY += SC_GUI::Input.scrollDelta * 0.5f;
    }
    
    int rows = ((int)filteredSkins.size() + cols - 1) / cols;
    float contentH = rows * (itemH + pad);
    if (kSkinScrollY > 0) kSkinScrollY = 0;
    if (kSkinScrollY < -(contentH - viewH + pad)) kSkinScrollY = -(contentH - viewH + pad);

    SC_GUI::SetClip(x, viewY, w, viewH);
    int displayIdx = 0;
    for (int i = 0; i < (int)filteredSkins.size(); i++) {
         float cX = x + 20 + (displayIdx % cols) * (itemW + pad);
         float cY = viewY + kSkinScrollY + (displayIdx / cols) * (itemH + pad);
         
         // Cull
         if (cY + itemH < viewY || cY > viewY + viewH) { displayIdx++; continue; }

         bool selected = (selectedKnifeSkinIndex == i);
         if (SC_GUI::SkinCard("kskin_" + filteredSkins[i].name, filteredSkins[i].name, filteredSkins[i].image_url, filteredSkins[i].rarity, cX, cY, itemW, itemH, selected, configManager->diskCacheEnabled)) {
             selectedKnifeSkinIndex = i;
             if (i != 0) {
                 // Garante que o modelo da faca está setado
                 if (skinManager->Knife.defIndex == 0)
                     skinManager->Knife = Knifes[selectedKnifeIndex];

                 SkinInfo_t s = filteredSkins[i];
                s.weaponType = WeaponsEnum::CtKnife;
                skinManager->AddSkin(s);
                s.weaponType = WeaponsEnum::Tknife;
                skinManager->AddSkin(s);
                RequestForceUpdate();
            } else {
                 // Vanilla — remove skin mas mantém o modelo
                 skinManager->Skins.erase(
                     std::remove_if(skinManager->Skins.begin(), skinManager->Skins.end(),
                         [](const SkinInfo_t& s) {
                             return s.weaponType == WeaponsEnum::CtKnife ||
                                    s.weaponType == WeaponsEnum::Tknife;
                         }),
                     skinManager->Skins.end());
                 RequestForceUpdate();
             }
         }
         displayIdx++;
    }
    SC_GUI::ResetClip();
}

void RenderMusicTab(float x, float y, float w, float h)
{
    // Search/Filter
    SC_GUI::TextInput("search_music", searchBuffer, 128, x + 20, y + 20, 300, 35, "Search Music Kits...");
    std::string query = searchBuffer;
    std::transform(query.begin(), query.end(), query.begin(), ::tolower);

    std::vector<int> filteredIndices;
    for (int i = 0; i < (int)musicKits.size(); i++) {
        if (!query.empty()) {
             std::string name = musicKits[i].name;
             std::transform(name.begin(), name.end(), name.begin(), ::tolower);
             if (name.find(query) == std::string::npos) continue;
        }
        filteredIndices.push_back(i);
    }

    // Scroll Logic
    static float mScrollY = 0.0f;
    float itemW = 140; float itemH = 100; float pad = 15;
    int cols = (int)((w - 40) / (itemW + pad));
    if (cols < 1) cols = 1;

    // Content Height
    int rows = ((int)filteredIndices.size() + cols - 1) / cols;
    float contentH = rows * (itemH + pad);
    float viewY = y + 70;
    float viewH = h - 70;

    // Input
    if (SC_GUI::Input.mousePos.x >= x && SC_GUI::Input.mousePos.x <= x + w &&
        SC_GUI::Input.mousePos.y >= viewY && SC_GUI::Input.mousePos.y <= viewY + viewH) {
         mScrollY += SC_GUI::Input.scrollDelta * 0.5f;
    }
    
    // Clamp
    if (mScrollY > 0) mScrollY = 0;
    if (mScrollY < -(contentH - viewH + pad)) mScrollY = -(contentH - viewH + pad);

    // Draw
    SC_GUI::SetClip(x, viewY, w, viewH);
    int displayIdx = 0;
    for (int idx : filteredIndices) {
        float cX = x + 20 + (displayIdx % cols) * (itemW + pad);
        float cY = viewY + mScrollY + (displayIdx / cols) * (itemH + pad);

        if (cY + itemH < viewY || cY > viewY + viewH) { displayIdx++; continue; }

        bool selected = (selectedMusicKitIndex == idx);
        // Use Rarity 3 (Rare/Blue) for Music Kits as default
        if (SC_GUI::SkinCard("music_" + std::to_string(idx), musicKits[idx].name, musicKits[idx].image_url, 3, cX, cY, itemW, itemH, selected, configManager->diskCacheEnabled)) {
             selectedMusicKitIndex = idx;
             skinManager->MusicKit = musicKits[idx];
             RequestForceUpdate();
        }
        displayIdx++;
    }
    SC_GUI::ResetClip();
    
    // Scrollbar
    if (contentH > viewH) {
        float ratio = viewH / contentH;
        float barH = viewH * ratio;
        float barY = viewY + (-mScrollY / contentH) * viewH;
        SC_GUI::DrawRoundedRect(x + w - 8, barY, 4, barH, 2, Color(255, 100, 100, 100));
    }
}



void RenderConfigTab(float x, float y, float w, float h)
{
    float curY = y + 20;

    // Config Input
    static char cfgNameBuf[64] = "";
    SC_GUI::TextInput("cfg_name", cfgNameBuf, 64, x + 20, curY, 200, 35, "Config Name");
    
    if (SC_GUI::Button("cfg_create_save", "Create / Save", x + 230, curY, 120, 35)) {
        std::string name = cfgNameBuf;
        if (!name.empty()) {
            configManager->Save(name);
            memset(cfgNameBuf, 0, 64);
        }
    }
    curY += 50;
    
    // Separator
    SC_GUI::DrawRect(x + 20, curY, w - 40, 1, SC_GUI::currentTheme.separator);
    curY += 20;

    // List Configs
    std::vector<std::string> configs = configManager->GetConfigs();
    
    // Scrollable Area
    float listH = h - (curY - y) - 20;
    
    static float scrollY = 0.0f;
    float contentH = configs.size() * 45.0f;
    
    // Input for List
     if (SC_GUI::Input.mousePos.x >= x && SC_GUI::Input.mousePos.x <= x + w &&
        SC_GUI::Input.mousePos.y >= curY && SC_GUI::Input.mousePos.y <= curY + listH) {
         scrollY += SC_GUI::Input.scrollDelta * 0.5f;
    }
    if (scrollY > 0) scrollY = 0;
    if (scrollY < -(contentH - listH)) scrollY = -(contentH - listH);
    if (contentH < listH) scrollY = 0;

    SC_GUI::SetClip(x, curY, w, listH);
    
    for (int i=0; i<(int)configs.size(); i++) {
        float itemY = curY + scrollY + (i * 45);
        if (itemY + 40 < curY || itemY > curY + listH) continue;

        // Background (largura deixa espaço para Load + Save + Excluir)
        SC_GUI::DrawRoundedRect(x + 20, itemY, w - 300, 35, 6, SC_GUI::currentTheme.contentBg);
        SC_GUI::DrawStringA(configs[i], x + 35, itemY + 10, SC_GUI::currentTheme.text, SC_GUI::mainFont, false);

        constexpr float btnW = 72.0f;
        constexpr float gap  = 6.0f;
        const float btnY = itemY;
        const float delX = x + w - 20.0f - btnW;
        const float savX = delX - gap - btnW;
        const float lodX = savX - gap - btnW;

        if (SC_GUI::Button("cfg_load_" + std::to_string(i), "Load", lodX, btnY, btnW, 35)) {
            configManager->Load(configs[i]);
        }

        if (SC_GUI::Button("cfg_save_" + std::to_string(i), "Save", savX, btnY, btnW, 35)) {
            configManager->Save(configs[i]);
        }

        if (SC_GUI::Button("cfg_del_" + std::to_string(i), "Excluir", delX, btnY, btnW, 35)) {
            configManager->RemoveConfig(configs[i]);
        }
    }
    
    SC_GUI::ResetClip();
}

void RenderSettingsTab(float x, float y, float w, float h)
{
    float curY = y + 20;
    
    // Configs below

    
    // Transparency
    SC_GUI::DrawStringA("Menu Transparency", x + 20, curY, Color(255, 255, 255), SC_GUI::mainFont, false);
    curY += 25;
    
    static float alphaVal = 255.0f;
    if (SC_GUI::Slider("alpha_slider", &alphaVal, 50.0f, 255.0f, x + 20, curY, 300, 20)) {
        overlay::GlobalAlpha = (BYTE)alphaVal;
    }
    curY += 40;

    // Disk Cache
    if (SC_GUI::Checkbox("disk_cache_check", "Enable Disk Cache", &configManager->diskCacheEnabled, x + 20, curY)) {
        if (!configManager->diskCacheEnabled) {
            SC_GUI::TextureCache.ClearDisk();
        }
    }
    curY += 40;

    // Themes
    SC_GUI::DrawStringA("Themes", x + 20, curY, Color(255, 255, 255), SC_GUI::mainFont, false);
    curY += 25;

    if (SC_GUI::Button("theme_darkred", "Dark Red (Default)", x + 20, curY, 200, 30)) {
        SC_GUI::currentTheme = {
            Color(255, 12, 12, 12),
            Color(255, 20, 20, 20),
            Color(255, 30, 30, 30),
            Color(255, 45, 45, 45),
            Color(255, 40, 40, 40),
            Color(255, 100, 100, 255),
            Color(255, 255, 255, 255),
            Color(255, 150, 150, 150) 
        };
    }
    curY += 35;

    if (SC_GUI::Button("theme_midblue", "Midnight Blue", x + 20, curY, 200, 30)) {
        SC_GUI::currentTheme = {
            Color(255, 15, 20, 30),
            Color(255, 20, 25, 40),
            Color(255, 40, 50, 70),
            Color(255, 30, 40, 60),
            Color(255, 30, 45, 65), // Separator
            Color(255, 0, 120, 215), // Blue Accent
            Color(255, 255, 255),
            Color(255, 170, 180, 200)
        };
    }
    curY += 45;
    
    // Config Section Header
    SC_GUI::DrawStringA("Configurations", x + 20, curY, Color(255, 100, 255, 100), SC_GUI::titleFont, false);
    curY += 40;

    RenderConfigTab(x, curY, w, h - (curY - y));
}

// --- Glove Tab ---
void RenderGloveTab(float x, float y, float w, float h)
{
    // Layout: Left column for Glove Types, Right area for Skins
    float typeW = 160.0f;
    float typeX = x + 10;
    float typeY = y + 10;
    
    // Background for Types
    SC_GUI::DrawFilledRoundedRect(typeX, typeY, typeW, h - 20, 8.0f, SC_GUI::currentTheme.sidebarBg);
    
    static int selectedGloveIdx = 0;
    float curY = typeY + 10;
    
    // Render Glove Types
    for (int i=0; i < (int)GloveTypes.size(); i++) {
         bool active = (selectedGloveIdx == i);
         // Mini Tab Button
         if (SC_GUI::TabButton("glove_type_" + std::to_string(i), GloveTypes[i].name, typeX + 5, curY, typeW - 10, 40, active)) {
             selectedGloveIdx = i;
             // Reset skin selection offset?
         }
         curY += 45;
    }

    // Right Side: Skins
    float skinX = x + typeW + 20;
    float skinY = y + 10;
    float skinW = w - typeW - 30;
    float skinH = h - 20;
    
    std::string currentGloveName = GloveTypes[selectedGloveIdx].name;
    
    std::vector<SkinInfo_t> gloves = skindb->GetGloveSkins(currentGloveName);
    
    // Grid Layout
    float cardW = 180;
    float cardH = 220;
    float gap = 15;
    int cols = (int)((skinW / (cardW + gap)));
    if (cols < 1) cols = 1;
    
    // Safety
    if (gloves.empty()) {
        SC_GUI::DrawStringA("No Skins Found", skinX + 20, skinY + 20, SC_GUI::currentTheme.text, SC_GUI::mainFont, false);
        return;
    }
    
    float totalH = ((gloves.size() + cols - 1) / cols) * (cardH + gap);
    
    // Scroll
    static float scrollY = 0.0f;
    if (SC_GUI::Input.mousePos.x >= skinX && SC_GUI::Input.mousePos.x <= skinX + skinW &&
        SC_GUI::Input.mousePos.y >= skinY && SC_GUI::Input.mousePos.y <= skinY + skinH) {
         scrollY += SC_GUI::Input.scrollDelta * 0.5f;
    }
    if (scrollY > 0) scrollY = 0;
    float maxScroll = -(totalH - skinH);
    if (maxScroll > 0) maxScroll = 0;
    if (scrollY < maxScroll) scrollY = maxScroll;

    SC_GUI::SetClip(skinX, skinY, skinW, skinH);
    
    int currentPaint = skinManager->Gloves.Paint;
    uint16_t currentDef = skinManager->Gloves.defIndex;
    
    for(int i=0; i<(int)gloves.size(); i++) {
        int col = i % cols;
        int row = i / cols;
        
        float drawX = skinX + col * (cardW + gap);
        float drawY = skinY + scrollY + row * (cardH + gap);
        
        if (drawY + cardH < skinY || drawY > skinY + skinH) continue;
        
        // Selected?
        // We need to check if current Glove Def matches AND paint matches
        bool isSelected = (currentPaint == gloves[i].Paint && currentDef == GloveTypes[selectedGloveIdx].defIndex);
        
        if (SC_GUI::SkinCard("glove_" + std::to_string(i), gloves[i].name, gloves[i].image_url, gloves[i].rarity, drawX, drawY, cardW, cardH, isSelected, configManager->diskCacheEnabled)) {
            // Apply Glove
            skinManager->Gloves.defIndex = GloveTypes[selectedGloveIdx].defIndex;
            skinManager->Gloves.Paint = gloves[i].Paint;
            RequestForceUpdate(); // Trigger update in main loop
        }
    }
    
    SC_GUI::ResetClip();
}

static int active_tab = 5; // 5 = Home (aba principal)
bool MenuOpen = true;

void RenderMenu()
{
    float w = 1000;
    float h = 700;
    
    static float x = -1;
    static float y = -1;
    // Init Center
    if (x == -1) {
        x = (overlay::G_Width - w) / 2;
        y = (overlay::G_Height - h) / 2;
    }

    // Dragging Logic (Header Area)
    if (SC_GUI::Input.leftClick) {
        // Allow dragging entire top header
        if (SC_GUI::Input.mousePos.x >= x && SC_GUI::Input.mousePos.x <= x + w &&
            SC_GUI::Input.mousePos.y >= y && SC_GUI::Input.mousePos.y <= y + 60) {
            x += SC_GUI::Input.mouseDelta.x;
            y += SC_GUI::Input.mouseDelta.y;
        }
    }

    // Navegacao programatica (ex.: clique num card de arma na aba Home)
    if (pendingTab >= 0) {
        active_tab = pendingTab;
        pendingTab = -1;
    }

    // Styles from Theme
    float sidebarW = 220.0f;
    float headerH = 60.0f;
    
    // Main Window Background
    SC_GUI::DrawRoundedRect(x, y, w, h, 8, SC_GUI::currentTheme.mainBg);
    
    // Sidebar Background
    SC_GUI::DrawRoundedRect(x, y, sidebarW, h, 8, SC_GUI::currentTheme.sidebarBg);

    // Vertical Separator
    SC_GUI::DrawRect(x + sidebarW, y, 1, h, SC_GUI::currentTheme.separator);

    // Window Border Outline
    SC_GUI::DrawStrokeRoundedRect(x, y, w, h, 8, SC_GUI::currentTheme.border, 1.0f);

    // --- Header / Logo Area (Top Left) ---
    // Dynamic Title
    static std::vector<std::string> titles = {
        "kami", "jeffrey", "azaki", "zotiq", "nir", 
        "jerem", "lbs", "rayene", "sosko", "zoulouu"
    };
    static int titleIdx = 0;
    static ULONGLONG lastChange = 0;
    ULONGLONG now = GetTickCount64();
    
    if (now - lastChange > 3000) {
        titleIdx = (titleIdx + 1) % titles.size();
        lastChange = now;
    }

    // Logo Text with Margin
    SC_GUI::DrawStringA(titles[titleIdx], x + 30, y + 30, SC_GUI::currentTheme.text, SC_GUI::titleFont, false);
    
    // --- Tabs (Sidebar) ---
    float tabY = y + 120;
    float tabH = 45;
    float tabW = sidebarW - 20; // Padding
    float tabX = x + 10;

    if (SC_GUI::TabButton("tab_home", "Principal", tabX, tabY, tabW, tabH, active_tab == 5)) active_tab = 5;
    if (SC_GUI::TabButton("tab_wep", "Weapons", tabX, tabY + 50, tabW, tabH, active_tab == 0)) active_tab = 0;
    if (SC_GUI::TabButton("tab_knife", "Knives", tabX, tabY + 100, tabW, tabH, active_tab == 2)) active_tab = 2;
    if (SC_GUI::TabButton("tab_gloves", "Gloves", tabX, tabY + 150, tabW, tabH, active_tab == 4)) active_tab = 4;
    if (SC_GUI::TabButton("tab_music", "Music Kits", tabX, tabY + 200, tabW, tabH, active_tab == 1)) active_tab = 1;
    if (SC_GUI::TabButton("tab_settings", "Settings", tabX, tabY + 250, tabW, tabH, active_tab == 3)) active_tab = 3;

    // --- Content Area ---
    float cX = x + sidebarW;
    float cY = y;
    float cW = w - sidebarW;
    float cH = h;

    // Clip Content Area
    SC_GUI::SetClip(cX, cY, cW, cH);
    switch (active_tab) {
        case 0: RenderWeaponTab(cX, cY, cW, cH); break;
        case 1: RenderMusicTab(cX, cY, cW, cH); break;
        case 2: RenderKnifeTab(cX, cY, cW, cH); break;
        case 3: RenderSettingsTab(cX, cY, cW, cH); break;
        case 4: RenderGloveTab(cX, cY, cW, cH); break;
        case 5: RenderHomeTab(cX, cY, cW, cH); break;
        default: RenderHomeTab(cX, cY, cW, cH); break;
    }
    SC_GUI::ResetClip();
}

void OnFrame()
{
     // Toggle Logic
    static bool prevInsert = false;
    bool insert = (GetAsyncKeyState(VK_INSERT) & 0x8000) != 0;
    if (insert && !prevInsert) {
        MenuOpen = !MenuOpen;
        overlay::SetInput(MenuOpen);
    }
    prevInsert = insert;

    // Pass our RenderMenu function to the overlay loop
    overlay::Render(RenderMenu, MenuOpen); 
}

void MenuThread()
{
	while (!overlay::ShouldQuit)
	{
		OnFrame(); 
	}
}

void UpdateActiveMenuDef(const uintptr_t localPlayer)
{
    if (!localPlayer) return;

    const uintptr_t pWeaponServices = mem.Read<uintptr_t>(localPlayer + Offsets::m_pWeaponServices);
    if (!pWeaponServices || pWeaponServices < 0x10000) return;

    const uint32_t hActiveWeapon = mem.Read<uint32_t>(pWeaponServices + Offsets::m_hActiveWeapon);
    if (hActiveWeapon == 0 || hActiveWeapon == 0xFFFFFFFF) return;

    const uintptr_t client_base = mem.GetModuleBase(L"client.dll");
    if (!client_base) return;
    const uintptr_t elist = mem.Read<uintptr_t>(client_base + Offsets::dwEntityList);
    if (!elist) return;

    const uint32_t idx = hActiveWeapon & 0x7FFF;
    const uintptr_t listentry = mem.Read<uintptr_t>(elist + 0x8 * (idx >> 9) + 0x10);
    if (!listentry) return;
    const uintptr_t activeWeapon = mem.Read<uintptr_t>(listentry + 0x70 * (idx & 0x1FF));
    if (!activeWeapon) return;

    const uintptr_t activeItem = activeWeapon + Offsets::m_AttributeManager + Offsets::m_Item;
    WeaponsEnum newDef = mem.Read<WeaponsEnum>(activeItem + Offsets::m_iItemDefinitionIndex);

    if (newDef != WeaponsEnum::none && newDef != CurrentWeaponDef) {
        CurrentWeaponDef = newDef;
        for (int i = 0; i < (int)WeaponList.size(); i++) {
            if (WeaponList[i].second == CurrentWeaponDef) {
                selectedWeaponListIdx = i;
                break;
            }
        }
    }
}

void InitMenu(const bool autoThread = false)
{
	overlay::Setup();
    if (autoThread) {
        std::thread menuthread(MenuThread);
        menuthread.detach();
    }
	std::cout << "GDI+ Menu Setup\n";
}
