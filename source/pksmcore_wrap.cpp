/* Shim fino sobre o PKSM-Core para o Pokemon Cloner (clone-only).
 * Adaptado do shim do Pokemon Save Editor V2. Diferencas principais:
 *  - cobre Gen 1/2/4/5/6/7 (o V2 so fazia Gen 6/7);
 *  - NENHUMA funcao de edicao (sem dinheiro, nivel 100 ou shiny-toggle);
 *  - o clone registra o Pokemon na Pokedex (sav->dex), que o V2 nao fazia;
 *  - gate de vitrine com as funcoes do proprio core (availableSpecies/
 *    Moves/Items/Abilities/Balls, formCount, invalidTransferReason);
 *  - construtor de PKX por geracao (nunca conversao entre geracoes).
 *
 * Regras de construcao por geracao (docs/seguranca.md §1.2-1.3):
 *  - Gen 1: sem habilidade/nature/PID/SID/Ball/item/met. IVs viram DVs
 *    (0-15, mapeamento IV*15/31); EVs viram stat exp (EV>0 -> 65535,
 *    senao 0). Shiny e nature NAO sao aplicados (o jogo nao os usa;
 *    PK1::nature/shiny sao A CONFIRMAR — ver seguranca.md §7.1).
 *    Item descartado (em Gen 1 o byte e o catchRate).
 *  - Gen 2: sem habilidade/PID/SID/Ball. Nature = EXP % 25: a EXP e
 *    calculada direto (base do nivel + delta) e o nivel e verificado
 *    depois; se a nature for impossivel naquele nivel, o gate recusa.
 *    Shiny = DVs fixos (o setter do core os forca). Item convertido
 *    nacional -> Gen 2 (ItemConverter::nationalToG2); sem equivalente,
 *    vitrine. Met level truncado em 6 bits pelo proprio core.
 *  - Gen 4: como Gen 6/7, mas sem country/region/consoleRegion e com
 *    habilidade oculta (slot 3) RECUSADA (A CONFIRMAR — §7.2).
 *  - Gen 5: como Gen 6/7, sem country/region/consoleRegion; oculta OK.
 *  - Gen 6/7: igual ao V2 (OT/TID/SID/idioma/pais herdados do save).
 *
 * Ordem dos setters (o shiny() precisa de especie, TID/SID, versao,
 * nature, genero, forma e abilityNumber ja definidos — getRandomPID).
 * Em Gen 2 a ordem e: DVs -> genero -> shiny (que reescreve os DVs)
 * -> EXP/nature. Em Gen 1/2 o genero e derivado dos DVs, entao o
 * setter de genero pode mudar o DV de Atk — a verificacao pos-clone
 * (main.c) pula o DV de Atk quando o genero foi especificado.
 *
 * invalidTransferReason(): o core verifica especie/golpes/forma/
 * habilidade/item/bola. Duas excecoes documentadas, tratadas aqui:
 *  (a) Gen 1: a checagem de item le PK1::heldItem2(), que em Gen 1 e
 *      o catchRate, nao um item segurado — o motivo ITEM e ignorado
 *      em Gen 1 (o gate proprio ja valida especie/golpes/forma).
 *  (b) Item "nenhum" (ID 0): se o conjunto de itens do core nao
 *      contiver o 0, o motivo ITEM com build sem item e ignorado.
 * O gate proprio (conjuntos do core) roda ANTES e cobre todas as
 * dimensoes; o invalidTransferReason() e a segunda confirmacao.
 */

#include "pksmcore_wrap.h"

#include "enums/Ball.hpp"
#include "enums/GameVersion.hpp"
#include "enums/Gender.hpp"
#include "enums/Generation.hpp"
#include "enums/Language.hpp"
#include "enums/PKXHandler.hpp"
#include "enums/Stat.hpp"
#include "pkx/PK1.hpp"
#include "pkx/PK2.hpp"
#include "pkx/PK4.hpp"
#include "pkx/PK5.hpp"
#include "pkx/PK6.hpp"
#include "pkx/PK7.hpp"
#include "pkx/PKX.hpp"
#include "sav/Sav.hpp"
#include "utils/DateTime.hpp"
#include "utils/ValueConverter.hpp"
#include "utils/random.hpp"

#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

namespace
{

std::shared_ptr<u8[]> g_buf; /* deleter vazio: aponta p/ o buffer do C */
std::unique_ptr<pksm::Sav> g_sav;
int g_openChecksumsOk = -1;

/* Finaliza a edicao e verifica: 1 ok, 0 falhou. */
int finishAndVerify(void)
{
    if (!g_sav)
    {
        return 0;
    }
    g_sav->finishEditing();
    return g_sav->checksumsValid() ? 1 : 0;
}

/* Ordem dos IVs/EVs do core: HP, Atk, Def, Spe, SpA, SpD — a mesma
 * das nossas listas (clone_data.h). */
const pksm::Stat STATS[6] = {pksm::Stat::HP, pksm::Stat::ATK, pksm::Stat::DEF,
                             pksm::Stat::SPD, pksm::Stat::SPATK, pksm::Stat::SPDEF};

/* Limite de especies por geracao (FORMAT_SPECIES_LIMIT do core). */
int speciesLimit(pksm::Generation gen)
{
    if (gen == pksm::Generation::ONE)
    {
        return 151;
    }
    if (gen == pksm::Generation::TWO)
    {
        return 251;
    }
    if (gen == pksm::Generation::FOUR)
    {
        return 493;
    }
    if (gen == pksm::Generation::FIVE)
    {
        return 649;
    }
    if (gen == pksm::Generation::SIX)
    {
        return 721;
    }
    if (gen == pksm::Generation::SEVEN)
    {
        return 807;
    }
    return 0;
}

/* Comprimento do PKX de caixa (getPKM) por geracao. Gen 1/2 dependem
 * do idioma do save (JP 59/63, INT 69/73). */
size_t boxLength(pksm::Generation gen, bool japanese)
{
    if (gen == pksm::Generation::ONE)
    {
        return japanese ? pksm::PK1::JP_LENGTH_WITH_NAMES
                        : pksm::PK1::INT_LENGTH_WITH_NAMES;
    }
    if (gen == pksm::Generation::TWO)
    {
        return japanese ? pksm::PK2::JP_LENGTH_WITH_NAMES
                        : pksm::PK2::INT_LENGTH_WITH_NAMES;
    }
    if (gen == pksm::Generation::FOUR)
    {
        return pksm::PK4::BOX_LENGTH;
    }
    if (gen == pksm::Generation::FIVE)
    {
        return pksm::PK5::BOX_LENGTH;
    }
    return 232; /* PK6/PK7 */
}

/* Resolve a habilidade pelo slot da build.
 * slot 0 (curado, sem slot definido): procura nas 3 posicoes da tabela
 * Personal a que tem o ID da build; nao achou -> ABILITY.
 * slot 1/2/3: setAbility(slot-1) e confere se a habilidade resultante
 * e o ID da build; divergiu -> ABILITY (ex.: Gengar Levitate em Gen 7,
 * onde o slot 0 e Cursed Body). */
int applyAbility(pksm::PKX* pk, const PksmBuild* b)
{
    if (b->ability_slot == 0)
    {
        for (u8 n = 0; n < 3; n++)
        {
            if (pk->abilities(n) == pksm::Ability(b->ability))
            {
                pk->setAbility(n);
                return pk->ability() == pksm::Ability(b->ability) ? CLONE_OK
                                                                  : CLONE_VITRINE_HABILIDADE;
            }
        }
        return CLONE_VITRINE_HABILIDADE;
    }
    pk->setAbility((u8)(b->ability_slot - 1));
    return pk->ability() == pksm::Ability(b->ability) ? CLONE_OK
                                                      : CLONE_VITRINE_HABILIDADE;
}

/* Constroi o PKX nativo da geracao do save a partir da build.
 * Nao escreve nada no save. Retorna nullptr + *reason em caso de
 * recusa/erro. O PKX devolvido pertence ao chamador. */
std::unique_ptr<pksm::PKX> buildPkx(const PksmBuild* b, uint32_t seed, int* reason)
{
    std::unique_ptr<pksm::PKX> pk;
    pksm::Generation gen;
    bool japanese = false;
    int limit;
    int r;

    *reason = CLONE_OK;
    if (!b || !g_sav)
    {
        *reason = CLONE_ERRO_ARGS;
        return nullptr;
    }
    gen = g_sav->generation();
    limit = speciesLimit(gen);
    if (limit == 0)
    {
        *reason = CLONE_ERRO_GERACAO;
        return nullptr;
    }
    if (b->species == 0 || b->species > limit || b->level == 0 || b->level > 100 ||
        b->nature > 24 || b->ability_slot > 3 || b->gender > 3)
    {
        *reason = CLONE_ERRO_ARGS;
        return nullptr;
    }
    /* Gen 4: habilidade oculta (slot 3) recusada ate confirmar o que
     * PersonalDPPtHGSS::ability(esp, 2) devolve (seguranca.md §7.2). */
    if (gen == pksm::Generation::FOUR && b->ability_slot == 3)
    {
        *reason = CLONE_VITRINE_OCULTA_GEN4;
        return nullptr;
    }
    /* Gate proprio, antes de construir: especie e golpes precisam
     * existir no jogo carregado (conjuntos do core). */
    if (g_sav->availableSpecies().count(pksm::Species(b->species)) == 0)
    {
        *reason = CLONE_VITRINE_ESPECIE;
        return nullptr;
    }
    for (int i = 0; i < 4; i++)
    {
        if (b->moves[i] != 0 &&
            g_sav->availableMoves().count(pksm::Move(b->moves[i])) == 0)
        {
            *reason = CLONE_VITRINE_GOLPE;
            return nullptr;
        }
    }
    if (b->form >= g_sav->formCount(pksm::Species(b->species)))
    {
        *reason = CLONE_VITRINE_FORMA;
        return nullptr;
    }
    if (gen != pksm::Generation::ONE && gen != pksm::Generation::TWO)
    {
        if (b->item != 0 &&
            g_sav->availableItems().count((int)b->item) == 0)
        {
            *reason = CLONE_VITRINE_ITEM;
            return nullptr;
        }
        if (g_sav->availableBalls().count(pksm::Ball::Poke) == 0)
        {
            *reason = CLONE_VITRINE_BOLA;
            return nullptr;
        }
    }

    pksm::seedRand(seed ? seed : 0x12345678u);
    japanese = (g_sav->language() == pksm::Language::JPN);
    pk = pksm::PKX::getPKM(gen, nullptr, boxLength(gen, japanese));
    if (!pk)
    {
        /* Provavel falta da tabela Personal da geracao. */
        *reason = CLONE_ERRO_PERSONAL;
        return nullptr;
    }

    pk->species(pksm::Species(b->species));
    pk->TID(g_sav->TID());
    pk->version(g_sav->version());
    /* Genero e forma: em Gen 4+ vao aqui (antes de ability/shiny, que
     * usam gender/forma no PID). Em Gen 1/2 sao derivados dos DVs e
     * sao definidos DEPOIS dos DVs, dentro do ramo abaixo. */
    if (gen != pksm::Generation::ONE && gen != pksm::Generation::TWO)
    {
        if (b->gender != 3)
        {
            pk->gender(pksm::Gender(b->gender));
        }
        pk->alternativeForm(b->form);
    }

    if (gen == pksm::Generation::ONE || gen == pksm::Generation::TWO)
    {
        /* ---- Gen 1/2: formato reduzido (seguranca.md §1.3.2) ---- */
        for (int i = 0; i < 4; i++)
        {
            pk->move((u8)i, pksm::Move(b->moves[i]));
            pk->healPP((u8)i);
            pk->PPUp((u8)i, 0);
        }
        for (int i = 0; i < 6; i++)
        {
            /* IV 0-31 -> DV 0-15 (IV*15/31); EV>0 -> stat exp maxima. */
            pk->iv(STATS[i], (u8)((b->ivs[i] * 15) / 31));
            pk->ev(STATS[i], b->evs[i] > 0 ? (u16)0xFFFF : (u16)0);
        }
        /* Forma (Unown) e genero DEPOIS dos DVs: ambos sao derivados
         * dos DVs em Gen 1/2 e os setters os ajustam. */
        pk->alternativeForm(b->form);
        if (b->gender != 3)
        {
            pk->gender(pksm::Gender(b->gender));
        }
        if (gen == pksm::Generation::TWO)
        {
            /* Shiny DEPOIS dos DVs/genero: o setter reescreve os DVs
             * (DEF/SPD/SPATK=10, ATK=7 se shiny; ATK=8 se nao). */
            pk->shiny(b->shiny != 0);
            /* Item: converte nacional -> Gen 2; sem equivalente, vitrine. */
            if (b->item != 0)
            {
                u16 g2 = pksm::ItemConverter::nationalToG2(b->item);
                if (g2 == pksm::ItemConverter::ITEM_NOT_CONVERTIBLE)
                {
                    *reason = CLONE_VITRINE_ITEM;
                    return nullptr;
                }
                auto pk2 = static_cast<pksm::PK2*>(pk.get());
                pk2->heldItem2((u8)g2);
                if (g_sav->availableItems().count((int)g2) == 0)
                {
                    *reason = CLONE_VITRINE_ITEM;
                    return nullptr;
                }
            }
            /* Nature = EXP % 25: calcula a EXP final direto e verifica
             * o nivel. Ordem correta: level() primeiro (EXP base), depois
             * experience() com o delta; nunca nature() depois de level(). */
            pk->level(b->level);
            {
                u32 baseExp = pk->experience();
                u32 delta = (u32)(((int)b->nature - (int)(baseExp % 25)) % 25 + 25) % 25;
                pk->experience(baseExp + delta);
                if (pk->level() != b->level)
                {
                    *reason = CLONE_VITRINE_NATURE_GEN2;
                    return nullptr;
                }
            }
            pk->metLocation(0);
            pk->metLevel(b->level); /* o core trunca em 6 bits (& 0x3F) */
            pk->otGender(g_sav->gender());
        }
        else
        {
            /* Gen 1: sem shiny, sem nature, sem item (o byte seria o
             * catchRate). So especie, nivel, golpes, DVs e stat exp. */
            pk->level(b->level);
        }
        pk->otName(g_sav->otName());
        pk->otFriendship(pk->baseFriendship());
        pk->language(g_sav->language());
        /* currentHandler e sempre OT em Gen 1/2 (setter vazio no core). */
    }
    else
    {
        /* ---- Gen 4/5/6/7: formato moderno ---- */
        int evTotal = 0;
        for (int i = 0; i < 6; i++)
        {
            if (b->evs[i] > 252)
            {
                *reason = CLONE_ERRO_ARGS;
                return nullptr;
            }
            evTotal += b->evs[i];
        }
        if (evTotal > 510)
        {
            *reason = CLONE_ERRO_ARGS;
            return nullptr;
        }
        pk->encryptionConstant(pksm::randomNumber(1, 0xFFFFFFFFu));
        pk->SID(g_sav->SID());
        pk->nature(pksm::Nature(b->nature));
        r = applyAbility(pk.get(), b);
        if (r != CLONE_OK)
        {
            *reason = r;
            return nullptr;
        }
        /* Habilidade resolvida: confere se ela existe neste jogo. */
        if (g_sav->availableAbilities().count(pk->ability()) == 0)
        {
            *reason = CLONE_VITRINE_HABILIDADE;
            return nullptr;
        }
        /* shiny() so depois de especie, TID/SID, versao, nature,
         * genero, forma e abilityNumber (getRandomPID). */
        pk->shiny(b->shiny != 0);
        pk->level(b->level);
        for (int i = 0; i < 4; i++)
        {
            pk->move((u8)i, pksm::Move(b->moves[i]));
            pk->healPP((u8)i);
            pk->PPUp((u8)i, 0);
        }
        for (int i = 0; i < 6; i++)
        {
            pk->iv(STATS[i], b->ivs[i]);
            pk->ev(STATS[i], b->evs[i]);
        }
        pk->heldItem(b->item);
        pk->ball(pksm::Ball::Poke);
        pk->metDate(Date((u8)1, (u8)1, (u32)2026)); /* corrigido pelo chamador */
        pk->metLevel(b->level);
        pk->metLocation(0);
        pk->otName(g_sav->otName());
        pk->otGender(g_sav->gender());
        pk->otFriendship(pk->baseFriendship());
        pk->language(g_sav->language());
        /* country/region/consoleRegion SO existem em PK6/PK7. */
        if (gen == pksm::Generation::SIX)
        {
            auto pk6 = static_cast<pksm::PK6*>(pk.get());
            pk6->country(g_sav->country());
            pk6->region(g_sav->subRegion());
            pk6->consoleRegion(g_sav->consoleRegion());
        }
        else if (gen == pksm::Generation::SEVEN)
        {
            auto pk7 = static_cast<pksm::PK7*>(pk.get());
            pk7->country(g_sav->country());
            pk7->region(g_sav->subRegion());
            pk7->consoleRegion(g_sav->consoleRegion());
        }
        pk->currentHandler(pksm::PKXHandler::OT);
    }

    /* Segunda confirmacao: invalidTransferReason() do core sobre o PKX
     * ja construido. Excecoes documentadas no cabecalho do arquivo. */
    {
        pksm::Sav::BadTransferReason bad = g_sav->invalidTransferReason(*pk);
        if (bad != pksm::Sav::BadTransferReason::OKAY)
        {
            if (gen == pksm::Generation::ONE)
            {
                /* Quirk (a): em Gen 1 o item lido e o catchRate. Ignora. */
            }
            else if (bad == pksm::Sav::BadTransferReason::ITEM && b->item == 0)
            {
                /* Quirk (b): build sem item. Ignora. */
            }
            else
            {
                switch (bad)
                {
                    case pksm::Sav::BadTransferReason::MOVE:
                        *reason = CLONE_VITRINE_GOLPE;
                        break;
                    case pksm::Sav::BadTransferReason::SPECIES:
                        *reason = CLONE_VITRINE_ESPECIE;
                        break;
                    case pksm::Sav::BadTransferReason::FORM:
                        *reason = CLONE_VITRINE_FORMA;
                        break;
                    case pksm::Sav::BadTransferReason::ABILITY:
                        *reason = CLONE_VITRINE_HABILIDADE;
                        break;
                    case pksm::Sav::BadTransferReason::ITEM:
                        *reason = CLONE_VITRINE_ITEM;
                        break;
                    case pksm::Sav::BadTransferReason::BALL:
                        *reason = CLONE_VITRINE_BOLA;
                        break;
                    default:
                        *reason = CLONE_ERRO_ARGS;
                        break;
                }
                return nullptr;
            }
        }
    }

    *reason = CLONE_OK;
    return pk;
}

void fillPkm(const pksm::PKX* pk, PksmPartyPkm* out)
{
    std::string ot;
    memset(out, 0, sizeof(*out));
    out->species = (uint16_t)pk->species();
    out->level   = pk->level();
    out->shiny   = pk->shiny() ? 1 : 0;
    out->nature  = static_cast<uint8_t>(pk->nature());
    out->form    = (uint8_t)pk->alternativeForm();
    for (int i = 0; i < 6; i++)
    {
        out->ivs[i] = pk->iv(STATS[i]);
    }
    for (int i = 0; i < 4; i++)
    {
        out->moves[i] = (uint16_t)pk->move((u8)i);
    }
    out->tid = pk->TID();
    out->sid = pk->SID();
    ot       = pk->otName();
    size_t n = ot.size() < 15 ? ot.size() : 15;
    memcpy(out->ot_name, ot.c_str(), n);
    out->ot_name[n] = '\0';
    out->empty      = 0;
}

} // namespace

extern "C" const char* pksmcore_reason_text(int reason)
{
    switch (reason)
    {
        case CLONE_OK:
            return "OK";
        case CLONE_VITRINE_ESPECIE:
            return "Especie nao existe neste jogo";
        case CLONE_VITRINE_GOLPE:
            return "Golpe nao existe neste jogo";
        case CLONE_VITRINE_FORMA:
            return "Forma nao existe neste jogo";
        case CLONE_VITRINE_HABILIDADE:
            return "Habilidade nao existe neste jogo";
        case CLONE_VITRINE_ITEM:
            return "Item nao existe neste jogo";
        case CLONE_VITRINE_BOLA:
            return "Bola nao existe neste jogo";
        case CLONE_VITRINE_OCULTA_GEN4:
            return "Habilidade oculta nao confirmada em Gen 4";
        case CLONE_VITRINE_NATURE_GEN2:
            return "Nature impossivel neste nivel (Gen 2)";
        case CLONE_ERRO_ARGS:
            return "Build invalida";
        case CLONE_ERRO_FINALIZAR:
            return "Falha ao finalizar o save";
        case CLONE_ERRO_PERSONAL:
            return "Falta a tabela Personal desta geracao";
        case CLONE_ERRO_GERACAO:
            return "Geracao nao suportada";
        default:
            return "Erro desconhecido";
    }
}

extern "C" int pksmcore_open(uint8_t* buf, uint32_t size)
{
    try
    {
        if (!buf || size == 0)
        {
            return -1;
        }
        pksmcore_close();
        g_buf = std::shared_ptr<u8[]>(buf, [](u8*) {});
        g_sav = pksm::Sav::getSave(g_buf, size);
        if (!g_sav)
        {
            g_buf.reset();
            return -1;
        }
        g_openChecksumsOk = g_sav->checksumsValid() ? 1 : 0;
        g_sav->beginEditing();
        return 0;
    }
    catch (...)
    {
        pksmcore_close();
        return -1;
    }
}

extern "C" void pksmcore_close(void)
{
    try
    {
        g_sav.reset();
        g_buf.reset();
        g_openChecksumsOk = -1;
    }
    catch (...)
    {
    }
}

extern "C" int pksmcore_open_checksums_ok(void)
{
    return g_openChecksumsOk;
}

extern "C" int pksmcore_generation(void)
{
    try
    {
        if (!g_sav)
        {
            return 0;
        }
        pksm::Generation gen = g_sav->generation();
        if (gen == pksm::Generation::ONE)
        {
            return 1;
        }
        if (gen == pksm::Generation::TWO)
        {
            return 2;
        }
        if (gen == pksm::Generation::FOUR)
        {
            return 4;
        }
        if (gen == pksm::Generation::FIVE)
        {
            return 5;
        }
        if (gen == pksm::Generation::SIX)
        {
            return 6;
        }
        if (gen == pksm::Generation::SEVEN)
        {
            return 7;
        }
        return 0;
    }
    catch (...)
    {
        return 0;
    }
}

extern "C" int pksmcore_version(void)
{
    try
    {
        if (!g_sav)
        {
            return 0;
        }
        return (int)(u8)g_sav->version();
    }
    catch (...)
    {
        return 0;
    }
}

extern "C" int pksmcore_game_name(char* out, size_t n)
{
    try
    {
        const char* name = "?";
        if (!g_sav || !out || n == 0)
        {
            return -1;
        }
        pksm::GameVersion v = g_sav->version();
        if (v == pksm::GameVersion::X)
        {
            name = "Pokemon X";
        }
        else if (v == pksm::GameVersion::Y)
        {
            name = "Pokemon Y";
        }
        else if (v == pksm::GameVersion::OR)
        {
            name = "Pokemon Omega Ruby";
        }
        else if (v == pksm::GameVersion::AS)
        {
            name = "Pokemon Alpha Sapphire";
        }
        else if (v == pksm::GameVersion::SN)
        {
            name = "Pokemon Sun";
        }
        else if (v == pksm::GameVersion::MN)
        {
            name = "Pokemon Moon";
        }
        else if (v == pksm::GameVersion::US)
        {
            name = "Pokemon Ultra Sun";
        }
        else if (v == pksm::GameVersion::UM)
        {
            name = "Pokemon Ultra Moon";
        }
        else if (v == pksm::GameVersion::D)
        {
            name = "Pokemon Diamond";
        }
        else if (v == pksm::GameVersion::P)
        {
            name = "Pokemon Pearl";
        }
        else if (v == pksm::GameVersion::Pt)
        {
            name = "Pokemon Platinum";
        }
        else if (v == pksm::GameVersion::HG)
        {
            name = "Pokemon HeartGold";
        }
        else if (v == pksm::GameVersion::SS)
        {
            name = "Pokemon SoulSilver";
        }
        else if (v == pksm::GameVersion::B)
        {
            name = "Pokemon Black";
        }
        else if (v == pksm::GameVersion::W)
        {
            name = "Pokemon White";
        }
        else if (v == pksm::GameVersion::B2)
        {
            name = "Pokemon Black 2";
        }
        else if (v == pksm::GameVersion::W2)
        {
            name = "Pokemon White 2";
        }
        else if (v == pksm::GameVersion::RD)
        {
            name = "Pokemon Red";
        }
        else if (v == pksm::GameVersion::GN)
        {
            name = "Pokemon Green/Blue";
        }
        else if (v == pksm::GameVersion::BU)
        {
            name = "Pokemon Blue (JP)";
        }
        else if (v == pksm::GameVersion::YW)
        {
            name = "Pokemon Yellow";
        }
        else if (v == pksm::GameVersion::GD)
        {
            name = "Pokemon Gold";
        }
        else if (v == pksm::GameVersion::SV)
        {
            name = "Pokemon Silver";
        }
        else if (v == pksm::GameVersion::C)
        {
            name = "Pokemon Crystal";
        }
        snprintf(out, n, "%s", name);
        return 0;
    }
    catch (...)
    {
        return -1;
    }
}

extern "C" int pksmcore_max_boxes(void)
{
    try
    {
        if (!g_sav)
        {
            return 0;
        }
        return g_sav->maxBoxes();
    }
    catch (...)
    {
        return 0;
    }
}

extern "C" int pksmcore_max_slots_per_box(void)
{
    try
    {
        int boxes;
        if (!g_sav)
        {
            return 0;
        }
        boxes = g_sav->maxBoxes();
        if (boxes <= 0)
        {
            return 0;
        }
        /* Sav1/Sav2 sobrescrevem maxSlot() = maxBoxes()*maxPkmInBox
         * (20 INT / 30 JPN); nas demais, maxSlot() = maxBoxes()*30. */
        return g_sav->maxSlot() / boxes;
    }
    catch (...)
    {
        return 0;
    }
}

extern "C" int pksmcore_language_jpn(void)
{
    try
    {
        if (!g_sav)
        {
            return -1;
        }
        return g_sav->language() == pksm::Language::JPN ? 1 : 0;
    }
    catch (...)
    {
        return -1;
    }
}

extern "C" int pksmcore_personal_ok(void)
{
    /* Tabelas Personal por geracao (romfs:/personal/, ver
     * include/PKSMCORE_CONFIG.h). Checa a existencia do arquivo;
     * o core so lanca runtime_error quando a tabela e USADA. */
    static const struct
    {
        int gen;
        const char* file;
    } need[] = {
        {1, "romfs:/personal/personal1"},
        {2, "romfs:/personal/personal2"},
        {4, "romfs:/personal/personal4"},
        {5, "romfs:/personal/personal5"},
        {6, "romfs:/personal/personal6"},
        {7, "romfs:/personal/personal7"},
    };
    int mask = 0;
    for (size_t i = 0; i < sizeof(need) / sizeof(need[0]); i++)
    {
        FILE* f = fopen(need[i].file, "rb");
        if (f)
        {
            fclose(f);
            mask |= (1 << (need[i].gen - 1));
        }
    }
    return mask;
}

extern "C" int pksmcore_species_available(int dex)
{
    try
    {
        if (!g_sav || dex < 1 || dex > 1025)
        {
            return -1;
        }
        return g_sav->availableSpecies().count(pksm::Species(dex)) > 0 ? 1 : 0;
    }
    catch (...)
    {
        return -1;
    }
}

extern "C" int pksmcore_gate_build(const PksmBuild* b, uint32_t seed)
{
    try
    {
        int reason = CLONE_OK;
        std::unique_ptr<pksm::PKX> pk = buildPkx(b, seed, &reason);
        /* O PKX e descartado: o gate nao escreve nada no save. */
        return reason;
    }
    catch (...)
    {
        return CLONE_ERRO_PERSONAL;
    }
}

extern "C" int pksmcore_party_count(void)
{
    try
    {
        if (!g_sav)
        {
            return 0;
        }
        return (int)g_sav->partyCount();
    }
    catch (...)
    {
        return 0;
    }
}

extern "C" int pksmcore_party_slot_empty(int slot)
{
    try
    {
        std::unique_ptr<pksm::PKX> pk;
        if (!g_sav || slot < 0 || slot >= 6)
        {
            return -1;
        }
        pk = g_sav->pkm((u8)slot);
        if (!pk)
        {
            return -1;
        }
        return pk->species() == pksm::Species::None ? 1 : 0;
    }
    catch (...)
    {
        return -1;
    }
}

extern "C" int pksmcore_read_party(int slot, PksmPartyPkm* out)
{
    try
    {
        std::unique_ptr<pksm::PKX> pk;
        if (!g_sav || !out || slot < 0 || slot >= 6)
        {
            return -1;
        }
        pk = g_sav->pkm((u8)slot);
        if (!pk || pk->species() == pksm::Species::None)
        {
            if (out)
            {
                memset(out, 0, sizeof(*out));
                out->empty = 1;
            }
            return -1;
        }
        fillPkm(pk.get(), out);
        return 0;
    }
    catch (...)
    {
        return -1;
    }
}

extern "C" int pksmcore_find_free_box(int* out_box, int* out_slot)
{
    try
    {
        int boxes, slots;
        if (!g_sav || !out_box || !out_slot)
        {
            return -2;
        }
        boxes = g_sav->maxBoxes();
        slots = pksmcore_max_slots_per_box();
        if (boxes <= 0 || slots <= 0)
        {
            return -2;
        }
        for (int box = 0; box < boxes; box++)
        {
            for (int slot = 0; slot < slots; slot++)
            {
                std::unique_ptr<pksm::PKX> pk = g_sav->pkm((u8)box, (u8)slot);
                if (pk && pk->species() == pksm::Species::None)
                {
                    *out_box  = box;
                    *out_slot = slot;
                    return 0;
                }
            }
        }
        return -1;
    }
    catch (...)
    {
        return -2;
    }
}

extern "C" int pksmcore_box_species(int box, int slot)
{
    try
    {
        std::unique_ptr<pksm::PKX> pk;
        if (!g_sav || box < 0 || box >= g_sav->maxBoxes() || slot < 0 ||
            slot >= pksmcore_max_slots_per_box())
        {
            return -1;
        }
        pk = g_sav->pkm((u8)box, (u8)slot);
        if (!pk)
        {
            return -1;
        }
        return (int)(uint16_t)pk->species();
    }
    catch (...)
    {
        return -1;
    }
}

extern "C" int pksmcore_read_box(int box, int slot, PksmPartyPkm* out)
{
    try
    {
        std::unique_ptr<pksm::PKX> pk;
        if (!g_sav || !out || box < 0 || box >= g_sav->maxBoxes() || slot < 0 ||
            slot >= pksmcore_max_slots_per_box())
        {
            return -1;
        }
        pk = g_sav->pkm((u8)box, (u8)slot);
        if (!pk || pk->species() == pksm::Species::None)
        {
            if (out)
            {
                memset(out, 0, sizeof(*out));
                out->empty = 1;
            }
            return -1;
        }
        fillPkm(pk.get(), out);
        return 0;
    }
    catch (...)
    {
        return -1;
    }
}

extern "C" int pksmcore_clone_build(const PksmBuild* b, uint32_t seed,
                                    int met_year, int met_month, int met_day,
                                    int dest, int slot, int box, int box_slot)
{
    try
    {
        std::unique_ptr<pksm::PKX> pk;
        pksm::Generation gen;
        int reason = CLONE_OK;
        if (!b || !g_sav)
        {
            return CLONE_ERRO_ARGS;
        }
        if (dest != 0 && dest != 1)
        {
            return CLONE_ERRO_ARGS;
        }
        if (met_year < 2000 || met_year > 2099 || met_month < 1 || met_month > 12 ||
            met_day < 1 || met_day > 31)
        {
            return CLONE_ERRO_ARGS;
        }
        /* Gate de novo por dentro: nunca escreve uma build vitrine. */
        pk = buildPkx(b, seed, &reason);
        if (!pk)
        {
            return reason;
        }
        gen = g_sav->generation();
        /* Data de encontro (metDate) com a data de hoje — o buildPkx
         * usou 01/01/2026 como placeholder; corrige aqui. Gen 1/2 nao
         * tem metDate (metYear/metMonth/metDay sao no-ops no core). */
        if (gen != pksm::Generation::ONE && gen != pksm::Generation::TWO)
        {
            pk->metDate(Date((u8)met_day, (u8)met_month, (u32)met_year));
        }

        if (dest == 0)
        {
            if (slot < 0 || slot >= 6)
            {
                return CLONE_ERRO_ARGS;
            }
            /* O setter do time nao atualiza a contagem em Gen 4-7:
             * ajustar. Em Gen 1/2 o setter ja faz isso sozinho. */
            if (gen != pksm::Generation::ONE && gen != pksm::Generation::TWO &&
                slot + 1 > (int)g_sav->partyCount())
            {
                g_sav->partyCount((u8)(slot + 1));
            }
            g_sav->pkm(*pk, (u8)slot);
        }
        else
        {
            int slots = pksmcore_max_slots_per_box();
            if (box < 0 || box >= g_sav->maxBoxes() || box_slot < 0 || box_slot >= slots)
            {
                return CLONE_ERRO_ARGS;
            }
            g_sav->pkm(*pk, (u8)box, (u8)box_slot, false);
        }
        /* Registra na Pokedex do save (visto + capturado). O V2 nao
         * fazia isso; o PKSM original faz em sav_inject_pkx(). dex()
         * ignora especies indisponiveis e ovos. */
        g_sav->dex(*pk);
        return finishAndVerify() ? CLONE_OK : CLONE_ERRO_FINALIZAR;
    }
    catch (...)
    {
        return CLONE_ERRO_FINALIZAR;
    }
}
