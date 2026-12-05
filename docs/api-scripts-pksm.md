# API de Scripts do PKSM — Documento de Pesquisa

**Pacote:** Pokémon Save Editor — listas competitiva + história como scripts PKSM (`.c`, picoC)
**Fork base:** https://github.com/DarknessMetal7/PKSM (fork de FlagBrew/PKSM, v10.4.2)
**Data da pesquisa:** 2026-12-04
**Método:** leitura da wiki oficial do PKSM-Scripts + leitura direta do código-fonte do PKSM
no commit `9cad156` e do PKSM-Scripts no commit `9b744f7` (clones rasos em `/tmp`,
apenas para consulta — nada foi alterado nem enviado).
**Idioma do documento:** pt-BR.

> **Regra de ouro deste documento:** só está listado aqui o que foi confirmado na wiki
> atual do FlagBrew ou no código-fonte lido. Tudo que não pôde ser confirmado está na
> seção 10 ("Não confirmado") — não invente funções fora desta lista.

---

## 1. Resumo executivo

- Os scripts do PKSM são de **dois tipos**: scripts **picoC** (arquivos `.c`, linguagem C
  interpretada dentro do app, com `#include <pksm.h>`) e scripts **legados `.pksm`**
  (binários: magic `PKSMSCRIPT` + trios offset/tamanho/payload/repetição, que escrevem
  bytes brutos no save). **Para as nossas listas, o formato correto é o `.c` (picoC)** —
  o `.pksm` só serve para pokes de valores fixos em offsets fixos e não sabe criar Pokémon.
- A API picoC é definida no arquivo `common/source/picoc/library_pksm.c` do PKSM
  (tabela `UnixFunctions` + `PlatformLibraryInit`) e implementada em
  `3ds/source/picoc/pksm_api.cpp`. **Essa é a fonte de verdade** — a wiki está
  desatualizada em vários pontos (ver seção 10).
- O fluxo canônico para criar um Pokémon num script é:
  `pkx_generate()` → `pkx_set_value()` (espécie, nível, nature, habilidade, item,
  golpes, IVs, EVs, shiny, forma) → `sav_inject_pkx()` / `party_inject_pkx()`,
  tudo entre `sav_box_decrypt()` e `sav_box_encrypt()`. O script de referência é
  `living-dex.c` (gera e injeta uma espécie por slot) e `generate-random-pkmn.c`
  (usa quase todos os campos que precisamos).
- **Compatibilidade (regra "vitrine"):** existe `sav_check_value()` — ela diz se uma
  espécie, golpe, item, habilidade ou Ball **existe no jogo carregado**. É o mecanismo
  oficial para decidir "injetável vs. só de vitrine" antes de injetar.
- Scripts **embutidos** entram no build: `genScripts.py` copia os `.c` de
  `external/PKSM-Scripts/src/` para `assets/romfs/scripts/` e o `make` os embute no
  RomFS do `.cia`/`.3dsx`. Scripts **no SD** (`/3ds/PKSM/scripts/`) funcionam sem
  recompilar — basta copiar o `.c` para o cartão.
- **Ícone/banner:** `assets/icon.png` (48×48) e `assets/banner.png` (256×128),
  `assets/audio.wav` (áudio do banner), `assets/app.rsf` (UniqueId `0xEC100` —
  **precisa mudar no fork**, senão conflita com o PKSM original).
- **Fundos:** o PKSM **não tem sistema de temas**. O fundo da UI são dois PNGs
  (`assets/gfx/ui/bg_style_top.png` 400×240 e `bg_style_bottom.png` 320×240)
  compilados num atlas (`ui_sheet.t3s`) e desenhados em praticamente todas as telas.
  Um `top.png`/`bottom.png` personalizado **só vale para o nosso app próprio**; no
  fork do PKSM, o máximo é substituir esses dois PNGs e recompilar — e o fundo passa
  a ser o mesmo em todas as telas, não só numa tela de listas.
- **Compilação do fork:** `git clone --recursive https://github.com/FlagBrew/PKSM.git`
  + `make all` (devkitARM + libctru/citro2d/etc.). Detalhes na seção 7.

---

## 2. Os dois formatos de script

### 2.1 picoC (`.c`) — o que vamos usar

- Arquivo-texto C interpretado em tempo de execução pelo picoC embutido no PKSM
  (fork do picoC, em `external/picoc`).
- Começa com `#include <pksm.h>` (header virtual fornecido pelo PKSM; não existe
  como arquivo — é registrado por `PlatformLibraryInit` em `library_pksm.c`).
- Ponto de entrada: `int main(int argc, char **argv)`.
- **Não precisa compilar**: o `.c` é lido e interpretado no 3DS. O que existe é um
  passo de "limpeza" no `genScripts.py` (normaliza `\r\n` → `\n`) ao embutir.
- Subconjunto de C90 — ver limites na seção 8.

### 2.2 Legado (`.pksm`) — não usar para as listas

Estrutura binária (documentada na wiki "Scripts Development"):

```
u8  magic[10]      // "PKSMSCRIPT"
u32 offset         // offset no save onde escrever
u32 length         // tamanho do payload
u8  payload[len]   // dados
u32 repeat_times   // quantas vezes repetir o payload em sequência
...                // repete o bloco para outros offsets
```

- Gerado por `PKSMScript.py` / `genScripts.py` a partir de arquivos `.txt` com
  argumentos (`-i <offset> <length> <payload> <repeat>`).
- Só escreve bytes brutos em offsets fixos — não cria Pokémon, não entende
  gerações, não recalcula nada. Serve para coisas como "set max money".
- O `ScriptScreen` distingue pelo nome: termina em `.c` → picoC; senão, tenta
  validar o magic e aplicar como `.pksm`.

---

## 3. API picoC verificada (fonte: `common/source/picoc/library_pksm.c`)

> Assinaturas copiadas **literalmente** da tabela `UnixFunctions` (linhas 11–121) e
> dos enums registrados em `PlatformLibraryInit` (linhas 123–163) do PKSM commit
> `9cad156`. Quando a implementação em `3ds/source/picoc/pksm_api.cpp` acrescenta
> um detalhe relevante, ele está anotado.

### 3.1 Argumentos do `main` e detecção do jogo

```c
int main(int argc, char **argv)
{
    unsigned char version = *argv[0];  // versão do jogo do save carregado
    ...
}
```

- `argc` é inútil — ignore.
- `argv[0]` é um ponteiro para **1 byte**: a versão do jogo (o mesmo número do
  campo "jogo de origem" de um Pokémon). É a forma oficial de detectar o jogo.
- `argv[1]` e `argv[2]` aparecem em versões antigas da wiki como "ponteiro p/ dados
  do save" e "tamanho do save" — **não confirmados no código atual**
  (`ScriptScreen::parsePicoCScript` passa exatamente **1 argumento**: `args[0] =
  &version`, ou seja, só `*argv[0]` existe; ver seção 10).

**Tabela de versões (`*argv[0]`)** — confirmada na wiki "PicoC Basics" e usada
em `living-dex.c`:

| `*argv[0]` | Jogo(s) | `*argv[0]` | Jogo(s) |
|---|---|---|---|
| 1 | Sapphire / Ruby* | 24 | X |
| 3 | Emerald | 25 | Y |
| 4 | FireRed / LeafGreen* | 26 | Alpha Sapphire |
| 7 | HeartGold / SoulSilver* | 27 | Omega Ruby |
| 10 | Diamond / Pearl* | 30 | Sun |
| 12 | Platinum | 31 | Moon |
| 20 | White | 32 | Ultra Sun |
| 21 | Black | 33 | Ultra Moon |
| 22 | White 2 | 35 | Red / Green (JP) / Blue (VC)* |
| 23 | Black 2 | 38 | Yellow (VC) |
| 39 | Gold / Silver (VC)* | 41 | Crystal (VC) |
| 42 | Let's Go, Pikachu! | 44 | Sword |
| 43 | Let's Go, Eevee! | 45 | Shield |

\* Jogos em pares pré-Gen 5 não se distinguem pelo conteúdo do save — o mesmo
valor vale para os dois jogos do par.

### 3.2 Funções de GUI (mensagens, menus, entrada do usuário)

```c
int  gui_choice(char* message);
void gui_warn(char* warning);
void gui_splash(char* notification);
int  gui_menu_6x5(char* question, int options, char** labels, struct pkx* pokemon, enum Generation generation);
int  gui_menu_10x2(char* question, int options, char** labels);
int  gui_menu_20x2(char* question, int options, char** labels);  // alias depreciado de gui_menu_10x2
void gui_keyboard(char* out, char* hint, int maxChars);
void gui_numpad(unsigned int* out, char* hint, int maxDigits);
int  gui_boxes(int* fromStorage, int* box, int* slot, int doCrypt);
```

| Função | Para que serve / comportamento confirmado |
|---|---|
| `gui_choice(msg)` | Pergunta Sim/Não. Retorna `1` se o usuário sair com **A**, `0` com **B**. |
| `gui_warn(msg)` | Mostra uma informação; só sai com **A**. (Apesar do nome, serve p/ qualquer mensagem simples.) |
| `gui_splash(msg)` | Mostra uma notificação temporária ("splash") — ex.: `"Generating pokemon\nThis might take awhile!"` em `generate-random-pkmn.c`. |
| `gui_menu_6x5(pergunta, n, labels, pokemons, gen)` | Menu com grade 6×5 mostrando **sprites de Pokémon** (usa `struct pkx {int species; int form;}` + `gen` p/ sprites/formas da geração certa). Retorna o índice escolhido. Usado em `DPPt - Honey Tree Manipulator.c`. |
| `gui_menu_10x2(pergunta, n, labels)` | Menu de texto 10 linhas × 2 colunas (20 opções). Retorna o índice escolhido. |
| `gui_menu_20x2(...)` | **Alias antigo** de `gui_menu_10x2` (o menu tinha 20 linhas, hoje tem 10). Mantido p/ compatibilidade. |
| `gui_keyboard(out, hint, maxChars)` | Abre o teclado do 3DS. `out` precisa ter espaço p/ a string + `\0`; o texto sai em UTF-8; `maxChars` conta o terminador. |
| `gui_numpad(out, hint, maxDigits)` | Abre o teclado numérico. `out` é ponteiro p/ `unsigned int` existente. |
| `gui_boxes(&fromStorage, &box, &slot, doCrypt)` | Deixa o usuário escolher um slot (caixa ou Storage do PKSM). `fromStorage`: 1 = Storage, 0 = PC do save. Retorna `0` se escolheu algo. `doCrypt`: 1 = ele mesmo descriptografa/criptografa as caixas; **use `0` se você já chamou `sav_box_decrypt()`**. |

Textos aceitam `\n`, mas a wiki recomenda testar — em `gui_choice`/`gui_warn`
o uso de `\n` é "não aconselhado".

### 3.3 Funções de save e storage

```c
int  sav_gbo(void);
int  sav_sbo(void);
void sav_box_decrypt(void);
void sav_box_encrypt(void);
void sav_get_pkx(char* data, int box, int slot);
void sav_inject_pkx(char* data, enum Generation type, int box, int slot, int doTradeEdits);
void party_get_pkx(char* data, int slot);
void party_inject_pkx(char* data, enum Generation type, int slot);
void bank_inject_pkx(char* data, enum Generation type, int box, int slot);
char* bank_get_pkx(enum Generation* type, int box, int slot);
int  bank_get_size(void);
void bank_select(void);
int  sav_get_value(enum SAV_Field field, ...);
int  sav_get_max(enum SAV_MaxField field, ...);
int  sav_check_value(enum SAV_CheckValue field, int value);
void sav_register_pkx_dex(char* data, enum Generation gen);
void sav_inject_wcx(char* data, enum Generation type, int slot, int alternateFormat);
int  sav_wcx_free_slot(void);
void sav_get_data(char* dataOut, unsigned int size, int off1, int off2);
void sav_set_data(char* data, unsigned int size, int off1, int off2);
int  sav_get_bit(int off1, int off2, int bit);
void sav_set_bit(int bitVal, int off1, int off2, int bit);
char  sav_get_byte(int off1, int off2);
void  sav_set_byte(char data, int off1, int off2);
short sav_get_short(int off1, int off2);
void  sav_set_short(short data, int off1, int off2);
int   sav_get_int(int off1, int off2);
void  sav_set_int(int data, int off1, int off2);
char* sav_get_string(int off1, int off2, unsigned int codepoints);
void  sav_set_string(char* string, int off1, int off2, unsigned int codepoints);
int  sav_get_palpark(char** out, int* outSize);
int  sav_set_palpark(char** data, enum Generation* gens, int inSize);
char* save_path(void);
```

| Função | Para que serve / detalhes confirmados no código |
|---|---|
| `sav_gbo()` / `sav_sbo()` | **Só Gen 4.** Retornam o offset do bloco *General* / *Storage* atual do save (saves Gen 4 têm 2 cópias em 3 blocos que se misturam). Em Gen 5+ retornam `0` (sem efeito). Ex. wiki: `sav_get_int(sav_gbo(), 0x80)` = dinheiro em Platinum. |
| `sav_box_decrypt()` / `sav_box_encrypt()` | Descriptografa / criptografa os dados das caixas do save. **Sempre em par, sempre nesta ordem**; edições de Pokémon de caixa vão entre as duas. A wiki e o código são enfáticos: não parear (ou inverter) produz resultados imprevisíveis. Depois do script, o `ScriptScreen` ainda chama `save->cryptBoxData(false)` (re-criptografa) — ver seção 5. |
| `sav_get_pkx(data, box, slot)` | Lê o Pokémon da caixa `box`, slot `slot`, para o buffer `data`. |
| `sav_inject_pkx(data, gen, box, slot, doTradeEdits)` | Escreve o Pokémon de `data` na caixa/slot. **Detalhes confirmados no código (`pksm_api.cpp`):** (1) converte o PKX para a geração do save (`save->transfer()` — se não houver caminho de transferência, mostra aviso `NO_TRANSFER_PATH` e não injeta); (2) recalcula o checksum (`refreshChecksum()`); (3) registra na Pokédex (`save->dex()`). `doTradeEdits`: `1` = aplica a lógica de troca ao injetar; `0` = não aplica. Os scripts oficiais usam `0` (`living-dex.c`, `generate-random-pkmn.c`). |
| `party_get_pkx(data, slot)` / `party_inject_pkx(data, gen, slot)` | Lê / escreve Pokémon do **time** (slot 0–5). |
| `bank_inject_pkx(data, gen, box, slot)` / `bank_get_pkx(&type, box, slot)` / `bank_get_size()` / `bank_select()` | Escrevem/lêem no **Storage (banco) interno do PKSM**. `bank_get_pkx` retorna ponteiro alocado (liberar depois — ver nota no wiki; o retorno é `char*`). `bank_select()` deixa o usuário escolher o banco ativo. |
| `sav_get_value(campo, ...)` | Lê valores "nomeados" do save (ver `SAV_Field` na seção 3.6). Ex.: `sav_get_value(SAV_MONEY)`, `sav_get_value(SAV_TID)`, `sav_get_value(SAV_ITEM, Medicine, 0)`. `SAV_OT_NAME` retorna string UTF-8 **que precisa de `free()`** (fazer cast p/ `char*`). TID/SID retornam o formato de 5 dígitos (pré-Gen 7). |
| `sav_get_max(campo, ...)` | Limites do save carregado (ver `SAV_MaxField`): `MAX_SLOTS` = nº **total** de slots de caixa do save (`save->maxSlot()`); `MAX_BOXES` = nº de caixas; `MAX_WONDER_CARDS`; `MAX_FORM` (precisa da espécie como argumento — `sav_get_max(MAX_FORM, especie)`); `MAX_IN_POUCH` (precisa do `Pouch`). Uso canônico em `living-dex.c`: `slotsPerBox = sav_get_max(MAX_SLOTS) / sav_get_max(MAX_BOXES)`. |
| `sav_check_value(campo, valor)` | **A função da regra "vitrine".** Retorna 1 se o valor existe no jogo carregado, 0 se não. Campos (`SAV_CheckValue`): `SAV_VALUE_SPECIES`, `SAV_VALUE_MOVE`, `SAV_VALUE_ITEM`, `SAV_VALUE_ABILITY`, `SAV_VALUE_BALL`. Implementação: consulta `save->availableSpecies()/availableMoves()/availableItems()/availableAbilities()/availableBalls()`. **Uso no nosso pacote:** antes de injetar, testar `sav_check_value(SAV_VALUE_SPECIES, especie)` (e o mesmo p/ golpes/item/habilidade); se 0, o Pokémon é *showcase-only* — listar com a marca, não injetar, não escrever nada. |
| `sav_register_pkx_dex(data, gen)` | Registra manualmente um Pokémon na Pokédex do save (o `sav_inject_pkx` já faz isso sozinho; útil p/ fluxos manuais). |
| `sav_inject_wcx(data, gen, slot, alternateFormat)` / `sav_wcx_free_slot()` | Injeta Wonder Card; `sav_wcx_free_slot()` retorna o primeiro slot livre (ou o índice máximo, se todos ocupados). `alternateFormat` muda o formato esperado (WC6FULL vs WC6, etc.); Gen 3 não é suportado (a chamada não faz nada). |
| `sav_get/set_data`, `sav_get/set_bit/byte/short/int`, `sav_get/set_string` | Acesso bruto a bytes do save. **Todos usam dois offsets:** `off1` = bloco (ver "Save Blocks" abaixo) e `off2` = offset dentro do bloco. `sav_get_string` retorna string alocada (**dar `free()`**); `sav_set_string` escreve UTF-8 e zera o resto. |
| `sav_get_palpark` / `sav_set_palpark` | Lê/escreve dados do Pal Park (transferência Gen 3→4). Irrelevante p/ as listas. |
| `save_path()` | Retorna o caminho do arquivo do save carregado no SD, ou `NULL` se for o save ativo de um título 3DS. String a liberar com `free()`. |

**Save Blocks (`off1`)** — confirmado na wiki "Save Functions":

| Geração | `off1` |
|---|---|
| Gen 3 | Nº do bloco: 0 = Small Block (Trainer Info), 1–4 = Large Block 1–4, 5–13 (5,6,7,8,9,A,B,C,D) = PC Block 0–8. `-1` = offset absoluto. |
| Gen 4 | `sav_gbo()` p/ bloco General, `sav_sbo()` p/ bloco Storage (ou os valores brutos). |
| Gen 8 | Chave do bloco (hex): Box `0x0d66012c`, Party `0x2985fe5d`, Items `0x1177c2c4`, PokeDex `0x4716c404`, BoxLayout `0x19722c89`, Misc `0x1b882b09`, TrainerCard `0x874da6fa`, PlayTime `0x8cbbfd90`, Status `0xf25c070e`, WondercardData `0x112d5141`, ArmorDex `0x3F936BA9`, CrownDex `0x3C9366F0`. |
| Demais gerações | `0`. |

### 3.4 Funções de Pokémon (PKX)

```c
void pkx_decrypt(char* data, enum Generation type, int isParty);
void pkx_encrypt(char* data, enum Generation type, int isParty);
int  pkx_box_size(enum Generation gen);
int  pkx_party_size(enum Generation gen);
void pkx_generate(char* data, int species);
int  pkx_is_valid(char* data, enum Generation gen);
void pkx_set_value(char* data, enum Generation gen, enum PKX_Field field, ...);
unsigned int pkx_get_value(char* data, enum Generation gen, enum PKX_Field field, ...);
void pkx_update_party_data(char* data, enum Generation gen);
int  pkx_ribbon_exists(enum Generation gen, enum Ribbon ribbon);
int  pkx_get_ribbon(char* data, enum Generation gen, enum Ribbon ribbon);
void pkx_set_ribbon(char* data, enum Generation gen, enum Ribbon ribbon, int hasRibbon);
int  max_pp(enum Generation gen, int move, int ppUps);
```

| Função | Para que serve / detalhes confirmados |
|---|---|
| `pkx_box_size(gen)` / `pkx_party_size(gen)` | Tamanho em bytes de **um** Pokémon no formato de caixa / time da geração. **Use sempre para alocar o buffer** (`malloc(pkx_box_size(gen))`) — nunca fixe o tamanho no código. (Gen 6/7: 232 caixa / 260 time, segundo o código V1 do projeto — não re-verificado no core; ver seção 10.) |
| `pkx_generate(data, species)` | **Apaga o buffer e cria um Pokémon padrão da espécie**, como o botão "gerar" da GUI do PKSM. Detalhe confirmado no código: ele gera **no formato da geração do save carregado** (não recebe `gen` como argumento — usa `TitleLoader::save->generation()` e `PkmUtils::getDefault()`), com OT/TID/SID padrão do `config.json` do PKSM. É a base de todo Pokémon criado por script. |
| `pkx_set_value(data, gen, campo, ...)` | Define um campo do Pokémon (variádica — ver tabela de campos abaixo). **É a função central das listas.** Implementação confirmada em `pksm_api.cpp` (linhas 1358+): cada campo chama o setter tipado do PKX (`pkm->level()`, `pkm->ability(Ability)`, `pkm->move(i, Move)`, etc.) e, no fim, copia os dados de volta p/ o buffer (Gen 3 copia `rawData()` inteiro). |
| `pkx_get_value(data, gen, campo, ...)` | Lê um campo (retorna `unsigned int`; fazer cast p/ o tipo certo). `OT_NAME`/`NICKNAME` retornam string alocada (dar `free()`); `POKERUS` retorna strain+days num só byte (nybble alto = strain, baixo = dias); `MOVE`/`PP`/`PP_UPS` pedem o índice (0–3) como argumento. |
| `pkx_is_valid(data, gen)` | Retorna 1 se o buffer contém um Pokémon (espécie ≠ 0 e ≤ espécie máxima), senão 0. |
| `pkx_update_party_data(data, gen)` | Recalcula os dados derivados de time (stats de batalha etc.) de um Pokémon de time. |
| `pkx_ribbon_exists / pkx_get_ribbon / pkx_set_ribbon` | Verifica/lê/define Ribbons (enum `Ribbon` enorme, ver seção 3.6). Não precisamos p/ as listas. |
| `max_pp(gen, move, ppUps)` | PP máximo de um golpe com N PP Ups. Uso canônico em `generate-random-pkmn.c`: `pkx_set_value(data, gen, PP, i, (rand() % max_pp(gen, move, ppUps)) + 1)`. |
| `pkx_decrypt / pkx_encrypt(data, gen, isParty)` | Criptografa/descriptografa um buffer PKX (ex.: p/ ler/escrever arquivos `.pk*`). `isParty`: 1 = formato de time, 0 = formato de caixa. ⚠️ **Ver seção 10 — as duas entradas aparecem trocadas na tabela do código (`library_pksm.c` linhas 60–61); evite usar diretamente até testar.** Na prática, `sav_box_decrypt/encrypt` + `sav_inject_pkx` já cuidam da criptografia. |

**Campos de `pkx_set_value` / `pkx_get_value` (`enum PKX_Field`)** — lista
completa e exata do código (ordem do `PlatformLibraryInit`):

```
OT_NAME, TID, SID, SHINY, LANGUAGE, MET_LOCATION, MOVE, BALL, LEVEL, GENDER,
ABILITY, IV_HP, IV_ATK, IV_DEF, IV_SPATK, IV_SPDEF, IV_SPEED, NICKNAME, ITEM,
POKERUS, EGG_DAY, EGG_MONTH, EGG_YEAR, MET_DAY, MET_MONTH, MET_YEAR, FORM,
EV_HP, EV_ATK, EV_DEF, EV_SPATK, EV_SPDEF, EV_SPEED, SPECIES, PID, NATURE,
FATEFUL, PP, PP_UPS, EGG, NICKNAMED, EGG_LOCATION, MET_LEVEL, OT_GENDER,
ORIGINAL_GAME
```

Argumentos extras por campo (confirmados na wiki + no código):

| Campo(s) | Argumentos depois de `(data, gen, campo)` | Observações |
|---|---|---|
| `OT_NAME`, `NICKNAME` | 1 string UTF-8 (terminada em `\0`) | `pkx_set_value(data, gen, NICKNAME, "Umbreon")`. |
| `MOVE`, `PP`, `PP_UPS` | 2 ints: `(índice 0–3, valor)` | Ex.: `pkx_set_value(data, gen, MOVE, 0, 492)`; `PP` normalmente = `max_pp(gen, golpe, ppUps)`. |
| `POKERUS` | 2 ints: `(strain, dias)` | Ex. em `generate-random-pkmn.c`: `pkx_set_value(data, gen, POKERUS, rand() % 16, rand() % 5)`. |
| `SPECIES`, `LEVEL`, `NATURE`, `ABILITY`, `ITEM`, `BALL`, `GENDER`, `FORM`, `TID`, `SID`, `PID`, `LANGUAGE`, `MET_LOCATION`, `MET_LEVEL`, `MET_DAY/MONTH/YEAR`, `EGG_DAY/MONTH/YEAR`, `EGG_LOCATION`, `ORIGINAL_GAME`, `OT_GENDER`, `SHINY` (0/1), `FATEFUL` (0/1), `EGG` (0/1), `NICKNAMED` (0/1) | 1 int | — |
| `IV_HP/ATK/DEF/SPATK/SPDEF/SPEED`, `EV_HP/ATK/DEF/SPATK/SPDEF/SPEED` | 1 int cada | IV 0–31; EV 0–252 por stat (total 510 — o core não valida; ver seção 10). |

Detalhes confirmados no código (`pksm_api.cpp`, `pkx_set_value`):

- `ABILITY` recebe o **ID da habilidade** (`pkm->ability(Ability{u8(v)})`) — o
  número da habilidade em si (ex.: 28 = Synchronize), **não** o slot (1/2/H).
  Não há campo de "ability slot" exposto na API. (No código V1 do projeto,
  `listas.c`, habilidade e slot eram escritos separadamente — no script, só o ID.)
- `NATURE`: 0–24 na ordem clássica (0 Hardy, 1 Lonely, 2 Brave, 3 Adamant,
  4 Naughty, 5 Bold, 6 Docile, 7 Relaxed, 8 Impish, 9 Lax, 10 Timid, 11 Hasty,
  12 Serious, 13 Jolly, 14 Naive, 15 Modest, 16 Mild, 17 Quiet, 18 Bashful,
  19 Rash, 20 Calm, 21 Gentle, 22 Sassy, 23 Careful, 24 Quirky) — mesma ordem
  usada em `listas.c`.
- `GENDER`: 0 = masculino, 1 = feminino, 2 = sem gênero (enum `Gender` do
  PKSM-Core/PKHeX — **não re-verificado no código local**; ver seção 10.
  `generate-random-pkmn.c` usa `rand() % 3`.)
- `SHINY`: 0/1 — o core ajusta o PID p/ o Pokémon ficar shiny (ou não).
- `NICKNAMED`: 0 = sem apelido (o jogo mostra o nome da espécie). `living-dex.c`
  faz `pkx_set_value(data, gen, NICKNAME, i18n_species(i+1))` seguido de
  `pkx_set_value(data, gen, NICKNAMED, 0)`.
- `FORM`: índice da forma (0 = padrão). `MAX_FORM` via `sav_get_max` diz
  quantas formas a espécie tem no save carregado.
- `ORIGINAL_GAME`: número da versão do jogo de origem (mesma tabela de
  `*argv[0]`).
- **Não existe campo `EXP`** na API — o nível (`LEVEL`) é o único controle; a
  EXP é derivada pelo core ao definir o nível (a confirmar — ver seção 10).

**Mapeamento `listas.c` (base curada, 30+30) → API de scripts:**

| Campo em `BuildPokemon` | Chamada de script |
|---|---|
| `species` | `pkx_generate(data, species)` (já define a espécie) ou `pkx_set_value(data, gen, SPECIES, species)` |
| `level` (100) | `pkx_set_value(data, gen, LEVEL, 100)` |
| `nature` | `pkx_set_value(data, gen, NATURE, nature)` |
| `ability` (ID) | `pkx_set_value(data, gen, ABILITY, ability)` |
| `item` | `pkx_set_value(data, gen, ITEM, item)` |
| `moves[4]` | `pkx_set_value(data, gen, MOVE, i, moves[i])` + `PP` com `max_pp(gen, moves[i], 0)` |
| `ivs[6]` | `pkx_set_value(data, gen, IV_HP/ATK/DEF/SPEED/SPATK/SPDEF, ivs[i])` (ordem do `listas.c`: HP, Atk, Def, **Spe**, SpA, SpD — atenção: o campo `IV_SPEED` é o 4º) |
| `evs[6]` | `pkx_set_value(data, gen, EV_HP/ATK/DEF/SPEED/SPATK/SPDEF, evs[i])` (mesma ordem) |
| `shiny` | `pkx_set_value(data, gen, SHINY, shiny)` |
| `form` | `pkx_set_value(data, gen, FORM, form)` |
| `gender` | `pkx_set_value(data, gen, GENDER, gender)` |
| `ability_slot` | **sem equivalente na API** (ver nota de `ABILITY` acima) |

### 3.5 IO, config, rede, i18n/texto, miscelânea, JSON

```c
char* current_directory(void);
struct directory* read_directory(char* dir);
void delete_directory(struct directory* dir);
char* cfg_default_ot(enum Generation gen);
unsigned short cfg_default_tid(enum Generation gen);
unsigned short cfg_default_sid(enum Generation gen);
int cfg_default_day(void);
int cfg_default_month(void);
int cfg_default_year(void);
char* net_ip(void);
int net_tcp_recv(char* buffer, int size, int* received);
int net_tcp_send(char* ip, int port, char* buffer, int size);
int net_udp_recv(char* buffer, int size, int* received);
int fetch_web_content(char** out, int* outSize, char* url);
char* i18n_species(int species);
char* i18n_form(int gameVersion, int species, int form);
char* ucs2_to_utf8(char* data);
char* utf8_to_ucs2(char* data);
void base64_decode(unsigned char** out, int* outSize, char* data, int size);
void base64_encode(char** out, int* outSize, unsigned char* data, int size);
int bz2_compress(unsigned char** out, int* outSize, unsigned char* data, int size);
int bz2_decompress(unsigned char** out, int* outSize, unsigned char* data, int size);
struct JSON* json_new(void);
void json_parse(struct JSON* out, char* data);
void json_delete(struct JSON* freed);
int json_is_valid(struct JSON* check);
int json_is_int(struct JSON* check);
int json_is_bool(struct JSON* check);
int json_is_string(struct JSON* check);
int json_is_array(struct JSON* check);
int json_is_object(struct JSON* check);
int json_get_int(struct JSON* get);
int json_get_bool(struct JSON* get);
char* json_get_string(struct JSON* get);
int json_array_size(struct JSON* get);
struct JSON* json_array_element(struct JSON* array, int index);
int json_object_contains(struct JSON* get, char* elemName);
struct JSON* json_object_element(struct JSON* object, char* elemName);
```

| Grupo | Detalhes confirmados |
|---|---|
| IO | `current_directory()` = diretório de onde o script foi chamado (string a liberar). `read_directory(dir)` retorna `struct directory {int count; char** files;}` — liberar com `delete_directory()`. Usado por `injector.c` p/ listar `/3ds/PKSM/inject`. |
| Config (`config.json` do PKSM) | `cfg_default_ot(gen)` / `cfg_default_tid(gen)` / `cfg_default_sid(gen)` retornam o OT/TID/SID padrão configurado no PKSM **para aquela geração** (a wiki antiga mostrava essas funções sem o argumento `gen` — o código atual exige `gen`). `cfg_default_ot` retorna string a liberar. `cfg_default_day/month/year` — o ano pode vir em 2 ou 4 dígitos; o script deve verificar e ajustar. Na prática, `pkx_generate()` já usa esses padrões — só chame `cfg_*` se for sobrescrever OT/TID/SID. |
| Rede | `net_ip()` (não liberar a string), `net_tcp_recv/send`, `net_udp_recv`, `fetch_web_content(&out, &outSize, url)` (baixa conteúdo web — usado por `legal-living-dex.c` p/ baixar PKX em base64 do site do FlagBrew). Retornam `0` em caso de sucesso. |
| i18n / texto | `i18n_species(n)` = nome da espécie no idioma do usuário (**não liberar nem editar** — ponteiro direto p/ os dados do PKSM). `i18n_form(versão, espécie, forma)` = nome da forma. `ucs2_to_utf8` / `utf8_to_ucs2` convertem strings (retorno a liberar). **Atenção:** a wiki fala em `utf16_to_utf8`/`utf8_to_utf16` — os nomes atuais no código são `ucs2_to_utf8`/`utf8_to_ucs2`. |
| base64 / bz2 | `base64_decode/encode`, `bz2_compress/decompress` — usados por `legal-living-dex.c` (PKX em base64). `bz2_decompress` retorna 0 em sucesso (verificar no uso real). |
| JSON | API mínima de JSON (`json_new/parse/delete/is_*/get_*/array_*/object_*`) — existe no código, mas **nenhum script oficial de exemplo a usa** p/ listas; documentada aqui só p/ completude. |

### 3.6 Enums e structs (exatos, do `PlatformLibraryInit`)

```c
struct pkx { int species; int form; };              // p/ gui_menu_6x5
struct directory { int count; char** files; };
struct JSON { void* dummy; };

enum Generation {
    GEN_FOUR, GEN_FIVE, GEN_SIX, GEN_SEVEN, GEN_LGPE,
    GEN_EIGHT, GEN_THREE, GEN_ONE, GEN_TWO
};
// ATENÇÃO: a ordem é essa (GEN_FOUR=0 ... GEN_TWO=8) — NÃO é ordem cronológica.
// Use os nomes, nunca os números.

enum SAV_Field {
    SAV_OT_NAME, SAV_TID, SAV_SID, SAV_GENDER, SAV_COUNTRY, SAV_SUBREGION,
    SAV_REGION, SAV_LANGUAGE, SAV_MONEY, SAV_BP, SAV_HOURS, SAV_MINUTES,
    SAV_SECONDS, SAV_ITEM
};
// SAV_ITEM exige (enum Pouch, slot). SAV_OT_NAME retorna string (free).

enum SAV_MaxField { MAX_SLOTS, MAX_BOXES, MAX_WONDER_CARDS, MAX_FORM, MAX_IN_POUCH };
// MAX_FORM exige a espécie; MAX_IN_POUCH exige o Pouch.

enum SAV_CheckValue {
    SAV_VALUE_SPECIES, SAV_VALUE_MOVE, SAV_VALUE_ITEM, SAV_VALUE_ABILITY, SAV_VALUE_BALL
};

enum Pouch {
    NormalItem, KeyItem, TM, Mail, Medicine, Berry, Ball, Battle, Candy, ZCrystals
};

enum Ribbon { RIB_ChampionKalos, RIB_ChampionG3Hoenn, RIB_ChampionSinnoh, ... };
// (lista completa no código, ~150 valores incl. marcas Gen 8 — ver library_pksm.c;
//  irrelevante p/ as listas, omitida aqui por tamanho)
```

**`enum Generation` — correspondência com `*argv[0]` (mapeamento usado por
`living-dex.c` e `generate-random-pkmn.c`):**

| `*argv[0]` | `Generation` | `*argv[0]` | `Generation` |
|---|---|---|---|
| 35, 36, 37, 38 | `GEN_ONE` | 24–27 | `GEN_SIX` |
| 39, 40, 41 | `GEN_TWO` | 30–33 | `GEN_SEVEN` |
| 1–5 | `GEN_THREE` | 42, 43 | `GEN_LGPE` |
| 7, 8, 10, 11, 12 | `GEN_FOUR` | 44, 45 | `GEN_EIGHT` |
| 20–23 | `GEN_FIVE` | — | — |

`checkGen()` (interno) aceita GEN_ONE…GEN_EIGHT e rejeita GEN_NINE/UNUSED com
`"Generation is not possible!"` — ou seja, **a API de scripts não suporta Gen 9**.

---

## 4. Esqueletos de exemplo

> Esqueletos **didáticos**, montados a partir de padrões reais de `living-dex.c`,
> `generate-random-pkmn.c` e `example.c` (PKSM-Scripts, commit `9b744f7`). Não são
> os scripts finais — o agente construtor deve adaptá-los às tabelas de builds.

### 4.1 Criar um Pokémon completo e injetar na caixa

```c
#include <pksm.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
    unsigned char version = *argv[0];
    enum Generation gen;

    /* Detecta a geração do save carregado (tabela da seção 3.6).
       Exemplo: X/Y/ORAS -> GEN_SIX; Sun/Moon/USUM -> GEN_SEVEN. */
    if (version == 24 || version == 25 || version == 26 || version == 27)
        gen = GEN_SIX;
    else if (version == 30 || version == 31 || version == 32 || version == 33)
        gen = GEN_SEVEN;
    else {
        gui_warn("Este script so funciona em X/Y/ORAS/SM/USUM.");
        return 1;
    }

    /* Exemplo: Umbreon competitivo (espécie 197) */
    char *data = malloc(pkx_box_size(gen));
    pkx_generate(data, 197);                       /* base: espécie 197 */
    pkx_set_value(data, gen, LEVEL, 100);
    pkx_set_value(data, gen, NATURE, 20);          /* 20 = Calm */
    pkx_set_value(data, gen, ABILITY, 28);         /* 28 = Synchronize */
    pkx_set_value(data, gen, ITEM, 211);           /* 211 = Leftovers */
    pkx_set_value(data, gen, MOVE, 0, 492);        /* Foul Play */
    pkx_set_value(data, gen, MOVE, 1, 273);        /* Wish */
    pkx_set_value(data, gen, MOVE, 2, 182);        /* Protect */
    pkx_set_value(data, gen, MOVE, 3, 215);        /* Heal Bell */
    pkx_set_value(data, gen, PP, 0, max_pp(gen, 492, 0));
    pkx_set_value(data, gen, PP, 1, max_pp(gen, 273, 0));
    pkx_set_value(data, gen, PP, 2, max_pp(gen, 182, 0));
    pkx_set_value(data, gen, PP, 3, max_pp(gen, 215, 0));
    pkx_set_value(data, gen, IV_HP, 31);
    pkx_set_value(data, gen, IV_ATK, 31);
    pkx_set_value(data, gen, IV_DEF, 31);
    pkx_set_value(data, gen, IV_SPATK, 31);
    pkx_set_value(data, gen, IV_SPDEF, 31);
    pkx_set_value(data, gen, IV_SPEED, 31);
    pkx_set_value(data, gen, EV_HP, 252);
    pkx_set_value(data, gen, EV_DEF, 4);
    pkx_set_value(data, gen, EV_SPDEF, 252);
    pkx_set_value(data, gen, SHINY, 0);
    pkx_set_value(data, gen, NICKNAMED, 0);

    sav_box_decrypt();
    sav_inject_pkx(data, gen, 0, 0, 0);            /* caixa 1 (0), slot 1 (0) */
    sav_box_encrypt();

    free(data);
    gui_warn("Umbreon injetado na Caixa 1, slot 1!");
    return 0;
}
```

### 4.2 Injetar no time (party)

```c
#include <pksm.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
    unsigned char version = *argv[0];
    enum Generation gen = GEN_SEVEN; /* determinar como no exemplo 4.1 */

    char *data = malloc(pkx_party_size(gen));   /* ATENÇÃO: party size, não box size */
    pkx_generate(data, 25);                     /* Pikachu */
    pkx_set_value(data, gen, LEVEL, 100);
    /* ... demais pkx_set_value ... */
    pkx_update_party_data(data, gen);           /* recalcula stats de time */
    party_inject_pkx(data, gen, 0);             /* slot 0 do time */
    free(data);
    return 0;
}
```

Notas: o time **não** precisa de `sav_box_decrypt/encrypt` (só as caixas
precisam). `pkx_update_party_data` existe para recalcular os dados derivados de
time — `generate-random-pkmn.c` não o chama antes de `party_inject_pkx`, então
seu uso exato é um ponto a confirmar (seção 10).

### 4.3 Detectar o jogo, checar compatibilidade (vitrine) e perguntar ao usuário

```c
#include <pksm.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
    unsigned char version = *argv[0];
    enum Generation gen;
    int maxSpecies;

    switch (version) {
        case 24: case 25: case 26: case 27:
            gen = GEN_SIX; maxSpecies = 721; break;
        case 30: case 31:
            gen = GEN_SEVEN; maxSpecies = 802; break;
        case 32: case 33:
            gen = GEN_SEVEN; maxSpecies = 807; break;
        default:
            gui_warn("Jogo nao suportado por este script.");
            return 1;
    }

    /* Regra vitrine: só injeta o que existe no jogo carregado. */
    if (!sav_check_value(SAV_VALUE_SPECIES, 809)) {   /* Melmetal: Gen 7+ */
        gui_warn("Melmetal nao existe neste jogo (vitrine). Nao sera injetado.");
    }

    if (!gui_choice("Injetar a lista competitiva?\nIsso sobrescreve os slots usados!"))
        return 0;   /* usuário cancelou com B */

    int slotsPerBox = sav_get_max(MAX_SLOTS) / sav_get_max(MAX_BOXES);
    char *data = malloc(pkx_box_size(gen));
    /* ... loop sobre a lista: pkx_generate + pkx_set_value ...
       sav_box_decrypt() antes do loop, sav_box_encrypt() depois ... */
    sav_box_decrypt();
    /* exemplo: injeta o Pokémon nº i da lista na posição i */
    /* sav_inject_pkx(data, gen, i / slotsPerBox, i % slotsPerBox, 0); */
    sav_box_encrypt();
    free(data);
    return 0;
}
```

**Padrão de loop recomendado** (copiado de `living-dex.c`): calcular
`slotsPerBox = sav_get_max(MAX_SLOTS) / sav_get_max(MAX_BOXES)` e mapear o
índice `i` da lista para `caixa = i / slotsPerBox`, `slot = i % slotsPerBox`.
**Aviso obrigatório:** injetar sobrescreve o que estiver nesses slots — os
scripts oficiais avisam ("move them to Storage before running this script").
Nossos scripts devem avisar com `gui_choice` antes de escrever.

---

## 5. Como os scripts são carregados e executados

### 5.1 Dois lugares: embutido (RomFS) e SD

| Tipo | Onde fica | Como entra |
|---|---|---|
| **Embutido (built-in)** | `romfs:/scripts/universal/` e `romfs:/scripts/<jogo>/` dentro do `.cia`/`.3dsx` | `genScripts.py` (PKSM-Scripts) copia os `.c` de `src/` para `scripts/`; o `3ds/Makefile` roda `genScripts.py` e move o resultado p/ `assets/romfs/scripts/` durante o `make` (ver seção 7). |
| **SD (customizado)** | `/3ds/PKSM/scripts/universal/` e `/3ds/PKSM/scripts/<jogo>/` no cartão SD | O usuário copia o arquivo `.c` (ou `.pksm`) para a pasta. Não precisa recompilar nada. |

Pastas por jogo (função `getScriptDir`, em
`3ds/source/gui/screen/ScriptScreen.cpp`, linhas ~50–110): `rgby` (Gen 1),
`gs` (Gen 2), `c` (Crystal), `rs`, `e`, `frlg`, `hgss`, `dp`, `pt`, `bw`,
`b2w2`, `xy`, `oras`, `sm`, `usum`, `lgpe`, `swsh` — ou `/scripts/<nº da
versão>` como fallback.

### 5.2 Como o usuário roda (tela Scripts)

Confirmado em `ScriptScreen.cpp` e nas strings de `assets/gui_strings/eng/`:

1. Com um save carregado, no **Menu Principal → Scripts** (ícone `icon_scripts`).
2. A tela abre mostrando os scripts **embutidos da pasta do jogo carregado**
   (`romfs:/scripts/<jogo>/`).
3. **Botões:**
   - **A** numa entrada: se for pasta, entra nela; se for script, pede confirmação
     (`"Do you want to use the following script?"`) e executa.
   - **B**: volta uma pasta / sai da tela (na raiz).
   - **X**: alterna entre **scripts embutidos (RomFS)** e **scripts do SD**
     (`/3ds/PKSM/scripts/...`).
   - **Y**: alterna entre **scripts universais** (`/scripts/universal`) e
     **scripts do jogo** (`/scripts/<jogo>`).
   - Textos na tela: `"Press A to execute script or enter folder. Press Y for
     universal scripts"` (tela de cima) e `"Press X to switch between built-in
     scripts and ones on the SD card"` (tela de baixo).
4. Scripts `.c` rodam pelo picoC (`parsePicoCScript`); qualquer outro arquivo é
   tratado como `.pksm` legado (valida o magic `PKSMSCRIPT`).

### 5.3 O que acontece ao executar um `.c`

Confirmado em `ScriptScreen::parsePicoCScript` (`ScriptScreen.cpp`, linhas
340–385):

- O botão HOME é bloqueado durante a execução (`aptSetHomeAllowed(false)`).
- O picoC é inicializado, o arquivo é interpretado e `main` é chamado com **1
  argumento** (`*argv[0]` = versão do jogo).
- `stdout` do script vai para um buffer de 4096 bytes; se o script sair com
  código ≠ 0, o PKSM mostra `"SCRIPTS_EXECUTION_ERROR"` + o arquivo, e abre uma
  tela de texto com a saída do script + `"Exit code: N"`.
- Ao terminar: se o banco (Storage) mudou, ele é salvo; as caixas são
  **re-criptografadas** (`TitleLoader::save->cryptBoxData(false)`); o picoC é
  limpo e o HOME é liberado.
- **Salvar o jogo:** as edições ficam no save **em memória**. O usuário precisa
  **salvar pelo botão de save do PKSM** (o botão circular no canto inferior
  direito da tela de toque; desde a v8.0.0, sair sem salvar pergunta se deseja
  salvar) — o script em si não grava o save no cartão/título. (Confirmado na
  wiki "Basics" e no relatório de pesquisa anterior.)

---

## 6. Onde vão ícone, banner e fundos no fork

### 6.1 Ícone e banner — `assets/`

Confirmado no repositório (commit `9cad156`) e no `3ds/Makefile` (linhas 125–132
e 343–351):

| Arquivo | Formato confirmado | Uso no build |
|---|---|---|
| `assets/icon.png` | **PNG 48×48 RGBA** (`file`: `48 x 48, 8-bit/color RGBA`) | `ICON := ../assets/icon.png`. Vira o ícone do SMDH (`.3dsx`) e do `.icn` do CIA (`bannertool makesmdh -s <título> -l <descrição> -p <autor> -i <ícone>`). |
| `assets/banner.png` | **PNG 256×128 RGBA** | `BANNER_IMAGE := ../assets/banner.png`. Vira o banner do CIA junto com o áudio (`bannertool makebanner -i banner.png -a audio.wav`). |
| `assets/audio.wav` | WAV (388 KB no original) | `BANNER_AUDIO := ../assets/audio.wav` — som do banner no Menu HOME. |
| `assets/app.rsf` | Texto (ROM Specification File) | `RSF_PATH := ../assets/app.rsf`. Define `UniqueId: $(APP_UNIQUE_ID)` e o resto das permissões do CIA. |

**Valores do `3ds/Makefile` que o fork precisa trocar:**

```make
UNIQUE_ID    := 0xEC100        # <-- TROCAR: é o ID do PKSM original.
PRODUCT_CODE := CTR-HB-PKSM    # <-- TROCAR: ex. CTR-HB-PKSE
ICON_FLAGS   := nosavebackups,visible
```

E no `Makefile` raiz (trocado junto):

```make
PKSM_TITLE       := PKSM                  # ex.: Pokemon Save Editor
PKSM_DESCRIPTION := Gen I to Gen VIII save manager
PKSM_AUTHOR      := FlagBrew              # ex.: DarknessMetal7
VERSION_MAJOR/MINOR/MICRO := 10/4/2
```

> ⚠️ **Se o fork mantiver `UNIQUE_ID 0xEC100`, o CIA do nosso editor vai
> colidir com o PKSM original instalado** (mesmo título no Menu HOME, mesmo
> extdata). Trocar o UniqueId é obrigatório. (O mesmo vale para o RSF do
> Tomodachi: lá o projeto já usa UniqueId próprio.)

### 6.2 Fundos da UI — `assets/gfx/ui/` (não há temas)

- **O PKSM não tem sistema de temas.** Busca por `theme` em `3ds/source`,
  `common/source`, `3ds/include` e `common/include` retornou **zero ocorrências**.
- O fundo que se vê em quase todas as telas são dois PNGs:
  - `assets/gfx/ui/bg_style_top.png` — **400×240** (tela de cima)
  - `assets/gfx/ui/bg_style_bottom.png` — **320×240** (tela de baixo)
- Eles entram no atlas `assets/gfx/ui/ui_sheet.t3s` (lista de arquivos, formato
  `rgba8888`), que é compilado para o RomFS (`ROMFS_GFXFILES`) e desenhado com
  `Gui::sprite(ui_sheet_bg_style_top_idx / _bottom_idx, 0, 0)` em telas como
  `MainMenu`, `StorageScreen`, `StatsEditScreen`, `MoveEditScreen`,
  `MiscEditScreen`, `InjectorScreen` e `BoxChoice`.
- Existem também `bg_top_greyscale.png` / `bg_bottom_greyscale.png` (400×240 /
  320×240) — variantes em cinza usadas em outros contextos.
- **Consequência para o pacote:** um `top.png`/`bottom.png` personalizado **não
  se aplica ao PKSM como "fundo da tela de listas"**. No fork, a única forma de
  trocar o fundo é **substituir `bg_style_top.png` e `bg_style_bottom.png` em
  `assets/gfx/ui/` e recompilar** — e o novo fundo aparece em **todas** as telas
  do app, não só numa tela nossa. Os arquivos `top.png`/`bottom.png` do pacote
  continuam válidos **apenas para o nosso app próprio** (o editor standalone);
  no fork PKSM eles não têm efeito. (É por isso que o outro subagente recebeu a
  instrução de pesquisar "onde o PKSM guarda ícone/banner/fundos" — a resposta é:
  ícone/banner sim, fundos só via esses dois PNGs do atlas.)
- Fundos/imagens em tempo de execução: na primeira inicialização o PKSM baixa
  assets adicionais para `/3ds/PKSM/assets/` (precisa de internet; sem eles o app
  fecha). Isso inclui sprites de Pokémon etc. — não inclui o fundo da UI.
- **Música:** `/3ds/PKSM/songs/` aceita MP3s como música de fundo (pasta no SD,
  não entra no build). Relevante para a fase futura de "música e efeitos" — no
  PKSM ela já existe por pasta, sem precisar mexer no código.

### 6.3 Outros arquivos de identidade do fork

- `assets/romfs/config.json` — config padrão do app.
- `assets/gui_strings/<idioma>/` — todas as strings da UI (inclui `pt/` —
  o PKSM já tem tradução pt-BR; as strings de scripts ficam em
  `eng/controls.json` etc.).
- README do fork: manter créditos FlagBrew + GPL-3.0 (o PKSM é GPLv3 com
  Termos Adicionais 7.b e 7.c — fork precisa manter licença e atribuição).

---

## 7. Compilação do fork

Confirmado no README do PKSM (seção "Building") e nos Makefiles:

```bash
git clone --recursive https://github.com/DarknessMetal7/PKSM.git
cd PKSM
make all        # ou: make release
```

- `git clone --recursive` é obrigatório: o repo tem submódulos (`core/` →
  PKSM-Core, `external/PKSM-Scripts`, `external/picoc`, e os submódulos do core
  `memecrypto` e `pcg-cpp`). Num clone existente: `git submodule init` +
  `git submodule update`.
- **Dependências (versões testadas no README):** devkitARM r68.1,
  devkitarm-gcc 16.1.0-1, devkitarm-rules 1.6.0-4, libctru 2.7.0-1, citro3d
  1.7.1-2, citro2d 1.7.0-1, 3ds-curl 8.4.0-1, 3ds-pkg-config 0.28-5, 3ds-bzip2
  1.0.8-1, 3ds-mpg123 1.31.3-3, 3dstools 1.3.1-3, tex3ds 2.3.0-4 (tudo via
  devKitPro pacman); rsync 3.2.7; pkg-config do sistema; `3dstool`,
  `bannertool` e `makerom` (só p/ o `.cia`); Python 3 + GitPython; node.js,
  pandoc, wkhtmltopdf e `github-wikito-converter` (só p/ a documentação HTML).

### 7.1 Os scripts entram no build? Sim — via RomFS

Alvos no `3ds/Makefile` (linhas 274–308):

```make
all:      ... _ROMFS_DEPS="$(ROMFS)/mg $(ROMFS)/scripts $(ROMFS)/i18n $(ROMFS)/personal"
no-scripts: ... _ROMFS_DEPS="$(ROMFS)/mg $(ROMFS)/i18n $(ROMFS)/personal"
no-gifts:   ... _ROMFS_DEPS="$(ROMFS)/scripts $(ROMFS)/i18n $(ROMFS)/personal"
no-deps:    ... _ROMFS_DEPS="$(ROMFS)/i18n $(ROMFS)/personal"

$(ROMFS)/scripts: $(SCRIPTSDEPS)      # SCRIPTS := ../external/PKSM-Scripts
    @cd $(SCRIPTS) && $(PYTHON) genScripts.py
    @rm -fr $(ROMFS)/scripts
    @cd $(SCRIPTS) && mv -f scripts ../../assets/romfs
```

- `make all` / `make release` **incluem os scripts** no RomFS.
- `make no-scripts` compila **sem** scripts embutidos.
- O que o `genScripts.py` faz (`PKSM-Scripts/genScripts.py`): apaga e recria a
  pasta `scripts/`; copia os `.c` de `src/universal/` → `scripts/universal/` e
  de `src/<jogo>/` → `scripts/<jogo>/` (só normalizando quebras de linha); e
  compila os `.txt` de `src/scripts<JG>.txt` em `.pksm` (via `PKSMScript.py`)
  para as pastas dos jogos. Ou seja: **os `.c` entram no build como texto, sem
  compilação** — o picoC os interpreta no 3DS.
- **Consequência prática p/ o pacote:** para os nossos scripts virarem
  "built-in" do fork, basta colocá-los em `external/PKSM-Scripts/src/universal/`
  (ou numa pasta de jogo, ex. `src/usum/`) antes do `make`. E mesmo sem
  recompilar, qualquer usuário pode usar os scripts copiando os `.c` para
  `/3ds/PKSM/scripts/` no SD.
- O `make` também gera `assets/romfs/mg` (Wonder Cards), `assets/romfs/i18n`
  (strings) e `assets/romfs/personal` (dados de espécies) — dependências que
  precisam estar presentes (vêm dos submódulos e de `assets/`).

### 7.2 Artefatos

`make all` gera `.3dsx` (+ `.smdh`) e, com `3dstool`/`bannertool`/`makerom`,
o `.cia`. O workflow de CI do fork (`.github/workflows/`) faz o mesmo no
GitHub Actions — é o caminho usado pelo projeto Tomodachi.

---

## 8. Limites do picoC (o que os scripts NÃO podem fazer)

Confirmado na wiki ("Differences From C90") e nas páginas de API:

- picoC é um **subconjunto de C90**, interpretado — não é C completo.
- **Sem pré-processador de verdade:** `#define` existe mas com limitações (só
  em expressões, precisa resultar num valor); `#if`/`#ifdef`/`#else`/`#endif`
  existem mas sem `defined()` e só em fronteiras de comando; `#include`
  funciona (é assim que `#include <pksm.h>` e `#include <stdlib.h>` entram).
- **Sem ponteiros para função.**
- **Sem classes de armazenamento** `static`, `extern`, `volatile`, `register`.
- **Evite arrays de tamanho variável** (`char buf[size];`) — a wiki recomenda
  `malloc(size)` + `free()` (foi o que `living-dex.c` e os exemplos fazem).
- Macros pré-definidas: `picoC_VERSION`, `LITTLE_ENDIAN` (=1), `BIG_ENDIAN` (=0).
- `printf`/`stdout` do script vão para um buffer interno (4096 bytes) mostrado
  só se o script falhar — não é um console interativo.
- O script roda com o HOME bloqueado e sem multithreading — scripts longos
  (ex.: injetar 1000+ Pokémon) travam a UI até terminar; `gui_splash()` existe
  justamente p/ avisar ("This might take awhile!").
- **Não há acesso direto ao save em disco** pelo script — tudo passa pelas
  funções da API sobre o save já carregado em memória.
- **Geração 9 não suportada** pela API (`checkGen` rejeita `GEN_NINE`).

---

## 9. Fontes consultadas

**Wiki oficial (FlagBrew/PKSM-Scripts) — lida via navegador em 2026-12-04:**

- https://github.com/FlagBrew/PKSM/wiki/Scripts-Development — "Scripts
  Development" (formato `.pksm`, compilação, documentação da API picoC)
- https://github-wiki-see.page/m/FlagBrew/PKSM-Scripts/wiki/PicoC-Basics —
  "PicoC Basics" (esqueleto, `argv[0]`, enums `Generation`/`Pouch`)
- https://github-wiki-see.page/m/FlagBrew/PKSM-Scripts/wiki/Save-Functions —
  "Save Functions" (`sav_get/set_*`, Save Blocks, `SAV_Field`, Wonder Cards,
  `sav_box_decrypt/encrypt`, `save_path`)
- https://github-wiki-see.page/m/FlagBrew/PKSM-Scripts/wiki/API-Changelog —
  "API Changelog" (histórico de funções por versão do PKSM)
- https://github.com/FlagBrew/PKSM/wiki/Built-In-Scripts — "Built In Scripts"
  (lista de scripts embutidos até v10.1.0, incl. `living-dex.c`,
  `legal-living-dex.c`, `generate-random-pkmn.c`, `injector.c`, `batch-edit.c`)
- https://github.com/FlagBrew/PKSM — README (Building, dependências, Working
  path, licença GPLv3 + 7.b/7.c)
- https://github.com/FlagBrew/PKSM-Scripts — README (instalação de scripts,
  formato, créditos)
- https://github-wiki-see.page/m/SNBeast/PKSM/wiki/Scripts-Development —
  espelho antigo da wiki (usado como fonte secundária; contém a API completa
  numa só página, mas desatualizada em pontos — ver seção 10)
- https://pksm.app/ — site oficial (resumo de recursos, scripts)

**Código-fonte — lido diretamente (clones rasos, só consulta):**

- `FlagBrew/PKSM`, commit `9cad156`:
  - `common/source/picoc/library_pksm.c` — **tabela completa da API**
    (`UnixFunctions`, linhas 11–121) e enums (`PlatformLibraryInit`, 123–163)
  - `3ds/source/picoc/pksm_api.cpp` (3.037 linhas) — implementação de
    `pkx_generate`, `pkx_set_value`, `pkx_get_value`, `sav_inject_pkx`,
    `sav_get_max`, `sav_check_value`, `pkx_encrypt/decrypt`, `cfg_default_*`,
    `checkGen`
  - `3ds/source/gui/screen/ScriptScreen.cpp` (385 linhas) — descoberta,
    navegação (X/Y/A/B), execução picoC/`.pksm`, `getScriptDir`
  - `3ds/Makefile` (linhas 42–132, 218–351) — `ICON`/`BANNER_IMAGE`/
    `BANNER_AUDIO`/`RSF_PATH`/`UNIQUE_ID`/`PRODUCT_CODE`, alvos `no-scripts`/
    `no-gifts`, regra `$(ROMFS)/scripts` com `genScripts.py`
  - `Makefile` (raiz) — `PKSM_TITLE`/`PKSM_DESCRIPTION`/`PKSM_AUTHOR`, versão
    10.4.2, alvos `release`/`no-scripts`/`no-gifts`/`no-deps`
  - `assets/app.rsf`, `assets/icon.png` (48×48), `assets/banner.png`
    (256×128), `assets/gfx/ui/bg_style_top.png` (400×240),
    `assets/gfx/ui/bg_style_bottom.png` (320×240), `assets/gfx/ui/ui_sheet.t3s`,
    `assets/gui_strings/eng/*.json` (strings `SCRIPTS_*`)
  - `3ds/source/gui/screen/MainMenu.cpp` (linha 82, 120–121) — entrada
    "Scripts" no menu principal
- `FlagBrew/PKSM-Scripts`, commit `9b744f7`:
  - `src/universal/living-dex.c` — **modelo principal** (gera + injeta por slot)
  - `src/universal/generate-random-pkmn.c` — modelo de `pkx_set_value` completo
    (LEVEL, IVs, NATURE, GENDER, POKERUS, MOVE, PP_UPS, PP via `max_pp`, ITEM,
    ABILITY, BALL, SHINY, NICKNAME, EGG; `party_inject_pkx`/`sav_inject_pkx`)
  - `src/universal/batch-edit.c` — edição em massa (lê com `sav_get_pkx`,
    edita, reinjeta; usa `pkx_get_value`/`pkx_set_value` p/ PID, SHINY,
    MET_YEAR/MONTH/DAY etc.)
  - `src/example.c` — demonstração de GUI (`gui_warn`, `gui_choice`,
    `gui_menu_6x5`, `gui_menu_10x2`, `gui_numpad`, `gui_keyboard`,
    `gui_boxes`) e de edição de caixa/time
  - `src/universal/injector.c`, `src/universal/legal-living-dex.c` — injeção
    via arquivos `.pkx` e via base64 da web
  - `genScripts.py`, `PKSMScript.py` — como os scripts entram no build

**Contexto prévio do projeto (arquivos locais, não web):**

- `~/workspace/research_notes/pksm-3ds-research-20261204-1857/report.md` —
  relatório geral do PKSM (jogos suportados, saves, checksums, instalação)
- `~/workspace/pokemon-save-editor-corrigido/source/listas.c` — base curada
  (30 competitivos + 30 história) e a ordem dos campos (nature 0–24; IVs/EVs
  HP, Atk, Def, Spe, SpA, SpD)

---

## 10. Não confirmado / divergências wiki × código

> Tudo aqui é algo que **não deu para confirmar** com as fontes acima, ou onde
> **wiki e código discordam**. O agente construtor deve tratar como pendente de
> teste no 3DS (ou de leitura do PKSM-Core), nunca como fato.

1. **`pkx_encrypt` / `pkx_decrypt` com nomes trocados no registro.**
   Em `library_pksm.c`, linhas 60–61:
   `{ pkx_encrypt, "void pkx_decrypt(char* data, enum Generation type, int isParty);" },`
   `{ pkx_decrypt, "void pkx_encrypt(char* data, enum Generation type, int isParty);" },`
   Ou seja, o ponteiro C `pkx_encrypt` (que criptografa, cf. `pksm_api.cpp`
   linha 814) está registrado sob o nome de script `pkx_decrypt`, e vice-versa.
   Pode ser bug real no PKSM 10.4.2 ou erro de leitura — **não use
   `pkx_encrypt`/`pkx_decrypt` nos scripts até testar no 3DS** qual direção cada
   nome realmente executa. Prefira `sav_box_decrypt/encrypt` + inject (que já
   cuidam da criptografia).
2. **Argumentos do `main` além de `argv[0]`.** A wiki antiga diz que `argv[0]` é
   ponteiro p/ os dados do save, `argv[1]` o tamanho e `argv[2]` a versão; a
   wiki atual diz que `*argv[0]` é a versão. O código (`parsePicoCScript`)
   passa **um único argumento** (`args[0] = &version`). Conclusão: **só
   `*argv[0]` (versão) existe** — mas não testamos em execução.
3. **`sav_inject_ekx`.** Citado no changelog da v6.0.0, mas **não existe** na
   tabela atual da API. Não usar.
4. **`SAV_MaxField` — wiki tem campos que o código não tem.** A wiki lista
   `MAX_SPECIES`, `MAX_MOVE`, `MAX_ITEM`, `MAX_ABILITY`, `MAX_BALL`; o código
   atual só tem `MAX_SLOTS, MAX_BOXES, MAX_WONDER_CARDS, MAX_FORM,
   MAX_IN_POUCH` (qualquer outro valor dá erro `"Field number %i is invalid"`).
   Para saber o nº máximo de espécies de um jogo, use a tabela da seção 3.1
   (151/251/386/493/649/721/802/807) — não existe função na API p/ isso.
5. **Nomes de conversão de texto.** A wiki documenta `utf16_to_utf8` /
   `utf8_to_utf16`; o código atual registra `ucs2_to_utf8` / `utf8_to_ucs2`.
   Usar os nomes do código.
6. **`sav_get_string` / `sav_set_string`.** A wiki antiga mostra assinatura de
   2 argumentos (offset único); o código atual exige
   `(off1, off2, codepoints)`. Usar a assinatura do código.
7. **`cfg_default_ot/tid/sid`.** A wiki mostra sem argumentos; o código atual
   exige `(enum Generation gen)`. Usar a assinatura do código.
8. **`gui_menu_20x2`.** É alias de `gui_menu_10x2` (o menu antigo de 20 linhas
   virou 10). Prefira `gui_menu_10x2`.
9. **Valores de `GENDER`.** Assumido 0 = masculino, 1 = feminino, 2 = sem
   gênero (enum `Gender` do PKSM-Core/PKHeX + `rand() % 3` em
   `generate-random-pkmn.c`). **Não re-verificado no código do core** (o
   submódulo `core/` não veio no clone raso).
10. **Tamanho do PKX por geração.** A API correta é `pkx_box_size(gen)` /
    `pkx_party_size(gen)` em tempo de execução. Os valores 232 (caixa) / 260
    (time) p/ Gen 6/7 vêm do código V1 do projeto (`listas.c`), não foram
    re-verificados no PKSM-Core aqui.
11. **EXP ao definir LEVEL.** Não existe campo `EXP` no `enum PKX_Field`. O
    esperado é que `pkx_set_value(..., LEVEL, n)` faça o core recalcular a EXP
    (como no PKHeX), mas isso **não foi verificado** no PKSM-Core.
    Se o teste no 3DS mostrar EXP zerada/errada, será preciso outro caminho.
12. **`ABILITY` e ability slot.** A API só expõe o ID da habilidade; não há
    campo de slot (1/2/Hidden). O esperado é que o core derive o slot a partir
    da espécie + ID, mas **não foi verificado** no PKSM-Core. Atenção especial
    p/ habilidades Hidden e p/ formas (ex.: Rotom-Wash, Landorus-Therian).
13. **`doTradeEdits` (1 vs 0).** Confirmado que `1` aplica "lógica de troca" e
    `0` não; **quais campos** a lógica de troca ajusta (HT, amizade etc.) não
    foi lido em detalhe. Os scripts oficiais usam `0` — manter `0` até prova
    em contrário.
14. **`pkx_update_party_data`.** Existe na API, mas nenhum script oficial de
    exemplo a chama antes de `party_inject_pkx`. Não confirmado se é necessária
    (ou se `party_inject_pkx` já recalcula os stats de time sozinho).
15. **Validação de EVs/IVs.** A API aceita qualquer int em `EV_*`/`IV_*` — não
    foi confirmado se o core limita (510 total / 252 por stat / 31 por IV) ou
    deixa passar valores ilegais. Nossos scripts devem validar antes.
16. **Limites práticos.** Não confirmados: nº máximo de scripts no RomFS, nº
    máximo de Pokémon que um script injeta antes de estourar tempo/memória do
    picoC, e se há limite de tamanho p/ arquivos `.c` no SD.
    **Pesquisa adicional (2026-12-04):** nenhum limite rígido de tamanho de
    script picoC foi encontrado na wiki do PKSM nem no código-fonte
    (`ScriptScreen::parsePicoCScript` lê o arquivo inteiro e o picoC o
    interpreta na RAM do 3DS; o `living-dex.c` oficial é orientado a dados
    — loops, não chamadas desenroladas — então não serve de referência de
    tamanho). Por prudência, os scripts deste pacote são divididos **por
    geração E por variação**: cada arquivo tem 721 (Gen 6) ou 807 (Gen 7)
    builds e ~104–117 KB, a mesma ordem de grandeza dos scripts da v1 do
    pacote. Um script único com as 5 variações teria ~550 KB e não foi
    testado. Os 12 scripts juntos somam ~1,3 MB no RomFS.
17. **O fork.** Esta pesquisa leu o **upstream FlagBrew/PKSM** (`9cad156`). O
    fork https://github.com/DarknessMetal7/PKSM **não foi comparado aqui** —
    assume-se idêntico ao upstream no momento do fork; se o fork já tiver
    commits próprios, re-verificar os arquivos citados.
18. **Salvar após o script.** Confirmado por código que o script edita o save
    em memória e que o `ScriptScreen` re-criptografa as caixas; a necessidade de
    apertar o botão de save do PKSM depois vem da wiki "Basics" (v8.0.0+) e do
    relatório anterior — não foi re-verificada nesta pesquisa.
