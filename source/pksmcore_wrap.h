#pragma once

/* Shim fino em C++ (source/pksmcore_wrap.cpp) sobre o PKSM-Core.
 * Adaptado do Pokemon Save Editor V2 (source/pksmcore_wrap.*) para o
 * Pokemon Cloner: cobre Gen 1/2 (Virtual Console), Gen 4/5 (DS) e
 * Gen 6/7 (3DS). NENHUMA funcao de edicao existe aqui (sem dinheiro,
 * sem nivel 100, sem trocar shiny de um Pokemon existente): o unico
 * caminho de escrita e pksmcore_clone_build(), que constroi um PKX
 * nativo da geracao do save e o injeta no time ou na caixa.
 *
 * Modelo de memoria: igual ao V2 — o buffer do save continua sendo um
 * malloc do lado C; o shim o referencia com um shared_ptr de deleter
 * vazio. A sessao DEVE ser fechada (pksmcore_close) antes de liberar
 * o buffer.
 *
 * Assinaturas do core usadas (pin 05f1be33c86d98ab379b7f0ae3db455e7782e50f,
 * verificadas nos headers raw do GitHub em 2026-12-04):
 *   pksm::Sav::getSave(shared_ptr<u8[]>, size_t) -> unique_ptr<Sav>
 *   Sav::generation(), version(), TID(), SID(), otName(), gender(),
 *   language(), country(), subRegion(), consoleRegion(), money() (so
 *   leitura — o Cloner nao escreve dinheiro), partyCount(), pkm(slot),
 *   pkm(box, slot), pkm(const PKX&, slot), pkm(const PKX&, box, slot, bool),
 *   maxBoxes(), maxSlot(), dex(const PKX&), finishEditing(),
 *   beginEditing(), checksumsValid(), availableSpecies/Moves/Items/
 *   Abilities/Balls(), formCount(Species), maxSpecies(), maxMove(),
 *   invalidTransferReason(const PKX&)
 *     (include/sav/Sav.hpp)
 *   pksm::PKX::getPKM(Generation, u8*, size_t, bool)
 *   PKX::species(), TID(), SID(), version(), nature(), gender(),
 *   alternativeForm(), setAbility(u8), abilities(u8), ability(),
 *   shiny(bool), level(u8), experience(u32), move(u8, Move), healPP(u8),
 *   PPUp(u8, u8), iv(Stat, u8), ev(Stat, u16), heldItem(u16),
 *   ball(Ball), metDate(Date), metLevel(u8), metLocation(u16),
 *   otName(string_view), otGender(Gender), otFriendship(u8),
 *   baseFriendship(), language(Language), currentHandler(PKXHandler),
 *   partyLevel(u8), updatePartyData(), encryptionConstant(u32),
 *   maxIV(), maxEV()
 *     (include/pkx/PKX.hpp, PK1.hpp, PK2.hpp, PK4.hpp, PK5.hpp,
 *      PK6.hpp, PK7.hpp)
 *   pksm::PK1::BOX_LENGTH 33 / PARTY_LENGTH 44,
 *   JP_LENGTH_WITH_NAMES 59 / INT_LENGTH_WITH_NAMES 69
 *   pksm::PK2::BOX_LENGTH 32 / PARTY_LENGTH 48,
 *   JP_LENGTH_WITH_NAMES 63 / INT_LENGTH_WITH_NAMES 73
 *   pksm::PK4::BOX_LENGTH 136 / PARTY_LENGTH 236
 *   pksm::PK5::BOX_LENGTH 136 / PARTY_LENGTH 220
 *   PK6/PK7: BOX 232 / PARTY 260 (como no V2)
 *   pksm::PK2::heldItem2(u8) + pksm::ItemConverter::nationalToG2(u16)
 *   e ITEM_NOT_CONVERTIBLE (include/utils/ValueConverter.hpp; usado
 *   pelo proprio core em Sav::invalidTransferReason, source/sav/Sav.cpp)
 *   pksm::seedRand(u32), pksm::randomNumber(u32, u32)
 *     (include/utils/random.hpp)
 *   Date(u8 dia, u8 mes, u32 ano) (include/utils/DateTime.hpp)
 *   Enums: Species/None, Nature, Gender (Male 0/Female 1/Genderless 2),
 *   Ball::Poke (= 4), Stat (HP, ATK, DEF, SPD, SPATK, SPDEF),
 *   PKXHandler::OT, Generation::ONE/TWO/FOUR/FIVE/SIX/SEVEN,
 *   GameVersion (RD 35, GD 39, SV 40, C 41, D 10, P 11, Pt 12, HG 7,
 *   SS 8, W 20, B 21, W2 22, B2 23, X 24, Y 25, AS 26, OR 27, SN 30,
 *   MN 31, US 32, UM 33), Language::JPN (= 1).
 */

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Parametros de uma build para clonar (mesmos campos de CloneBuild em
 * clone_data.h, mais a forma ja resolvida pelo app).
 * ivs/evs na ordem: HP, Atk, Def, Spe, SpA, SpD.
 * ability_slot: 0 = "padrao" (build curado sem slot definido — o shim
 *   resolve o slot pela tabela Personal, procurando o slot cuja
 *   habilidade seja o ID da build; se nenhum slot tiver esse ID, o
 *   gate recusa com ABILITY), 1 = hab1, 2 = hab2, 3 = oculta.
 * gender: 0 macho, 1 femea, 2 sem genero, 3 = padrao (nao define). */
typedef struct {
    uint16_t species;
    uint8_t form;
    uint8_t level;
    uint8_t nature;
    uint16_t ability;      /* ID de referencia (o core deriva a
                              habilidade do slot via setAbility) */
    uint8_t ability_slot;
    uint16_t item;
    uint16_t moves[4];
    uint8_t ivs[6];
    uint8_t evs[6];
    uint8_t shiny;
    uint8_t gender;
} PksmBuild;

/* Info lida de um slot do time ou da caixa (para exibir e verificar). */
typedef struct {
    uint16_t species;
    uint8_t level;
    uint8_t shiny;
    uint8_t nature;
    uint8_t form;
    uint8_t ivs[6];
    uint16_t moves[4];
    uint16_t tid, sid;
    char ot_name[16];
    int empty;
} PksmPartyPkm;

/* Motivos de recusa do gate (vitrine). 0 = pode clonar. */
#define CLONE_OK 0
#define CLONE_VITRINE_ESPECIE 1
#define CLONE_VITRINE_GOLPE 2
#define CLONE_VITRINE_FORMA 3
#define CLONE_VITRINE_HABILIDADE 4
#define CLONE_VITRINE_ITEM 5
#define CLONE_VITRINE_BOLA 6
#define CLONE_VITRINE_OCULTA_GEN4 7 /* habilidade oculta em Gen 4: A CONFIRMAR */
#define CLONE_VITRINE_NATURE_GEN2 8 /* nature impossivel naquele nivel (Gen 2) */
#define CLONE_ERRO_ARGS 9
#define CLONE_ERRO_FINALIZAR 10
#define CLONE_ERRO_PERSONAL 11
#define CLONE_ERRO_GERACAO 12

/* Texto curto do motivo (para a UI). Nunca retorna NULL. */
const char* pksmcore_reason_text(int reason);

/* Abre o save que ja esta no buffer (buf/size). O buffer precisa
 * continuar vivo ate pksmcore_close(). Retorna 0 se ok;
 * -1 se o save nao foi reconhecido pelo core (Sav::getSave nulo). */
int pksmcore_open(uint8_t* buf, uint32_t size);
/* Fecha a sessao (destroi o Sav). Chamar antes de liberar o buffer. */
void pksmcore_close(void);
/* 1 se os checksums do save estavam validos na abertura, 0 se
 * invalidos, -1 sem sessao. O Cloner RECUSA clonar com checksums
 * invalidos na abertura (docs/seguranca.md §3.2) — mais duro que o V2. */
int pksmcore_open_checksums_ok(void);

/* Geracao do save aberto: 1, 2, 4, 5, 6 ou 7; 0 = nao suportada
 * (Gen 3, LGPE, Gen 8/9) ou sem sessao. */
int pksmcore_generation(void);
/* GameVersion numerica do core (X=24, US=32, RD=35, ...). 0 sem sessao. */
int pksmcore_version(void);
/* Nome do jogo para exibir ("Pokemon Ultra Sun", "Pokemon Gold", ...).
 * 0 ok, -1 erro. A fonte e o Sav, nao o nome da pasta do Checkpoint. */
int pksmcore_game_name(char* out, size_t n);
/* Quantidade de caixas do save (Sav::maxBoxes). 0 sem sessao. */
int pksmcore_max_boxes(void);
/* Slots por caixa (Sav::maxSlot()/maxBoxes(): 20 INT ou 30 JPN em
 * Gen 1/2; 30 nas demais). 0 sem sessao. */
int pksmcore_max_slots_per_box(void);
/* 1 se o save e japones (Gen 1/2: caixas de 30 e nomes de 6 chars),
 * 0 se nao, -1 sem sessao. */
int pksmcore_language_jpn(void);

/* Bitmask de tabelas Personal presentes em romfs:/personal/:
 * bit (gen-1): Gen 1 = 1, Gen 2 = 2, Gen 4 = 8, Gen 5 = 16,
 * Gen 6 = 32, Gen 7 = 64. Sem a tabela da geracao, o clone daquela
 * geracao falha com CLONE_ERRO_PERSONAL. */
int pksmcore_personal_ok(void);

/* 1 se a especie existe no jogo carregado (availableSpecies), 0 se
 * nao (vitrine), -1 sem sessao. */
int pksmcore_species_available(int dex);

/* Gate de vitrine: constroi o PKX em memoria (dry-run, sem escrever
 * nada no save) e valida especie/golpes/forma/habilidade/item/bola
 * com as funcoes do proprio core + invalidTransferReason().
 * Retorna CLONE_OK (0) ou um dos motivos CLONE_VITRINE_* / CLONE_ERRO_*.
 * seed alimenta o RNG do core (PID/shiny). */
int pksmcore_gate_build(const PksmBuild* b, uint32_t seed);

/* Quantidade de Pokemon no time (Sav::partyCount). 0 sem sessao. */
int pksmcore_party_count(void);
/* 1 se o slot do time esta vazio, 0 se ocupado, -1 erro. */
int pksmcore_party_slot_empty(int slot);
/* Le um slot do time para out. 0 ok, -1 vazio/invalido. */
int pksmcore_read_party(int slot, PksmPartyPkm* out);

/* Primeiro espaco vazio da caixa (maxBoxes x slots por caixa).
 * 0 ok (box/slot saidos); -1 caixa cheia; -2 erro. */
int pksmcore_find_free_box(int* out_box, int* out_slot);
/* Especie no slot da caixa (para verificar o clone). 0 se vazio,
 * -1 erro. */
int pksmcore_box_species(int box, int slot);
/* Le um slot da caixa para out (mesmo layout de PksmPartyPkm).
 * 0 ok, -1 vazio/invalido. */
int pksmcore_read_box(int box, int slot, PksmPartyPkm* out);

/* Constroi um PKM a partir da build com o core e o grava no
 * destino (dest: 0 = time/slot, 1 = caixa/box, box_slot).
 * Faz o gate de novo por dentro (nunca escreve uma build vitrine),
 * injeta, registra na Pokedex (sav->dex), termina com
 * finishEditing() + checksumsValid().
 * seed alimenta o RNG do core (PID, encryption constant);
 * met_year e o ano completo (ex.: 2026), met_month 1-12,
 * met_day 1-31. TID/SID/OT/versao/idioma/pais/regiao sao lidos
 * do proprio save (Sav), nao dos parametros.
 * Retorna CLONE_OK (0) ou um motivo CLONE_VITRINE_* / CLONE_ERRO_*.
 * Em caso de erro, NADA foi gravado em disco pelo shim (o buffer em
 * memoria pode estar sujo — o app restaura o .bak e recarrega). */
int pksmcore_clone_build(const PksmBuild* b, uint32_t seed,
                         int met_year, int met_month, int met_day,
                         int dest, int slot, int box, int box_slot);

#ifdef __cplusplus
}
#endif
