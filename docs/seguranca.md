# Segurança — Pokémon Cloner (clone-only, sobre PKSM-Core)

**Projeto:** Pokémon Cloner (repositório GitHub: `Pokemon-Cloner`) — clonar builds pré-validadas (competitivo/história,
10 variações por espécie) para o save, sem nenhuma UI de edição.
**Gerações cobertas:** Gen 1/2 (Virtual Console no 3DS), Gen 4/5 (cartucho de DS),
Gen 6/7 (cartucho de 3DS).
**Motor:** PKSM-Core do FlagBrew, commit fixado
`05f1be33c86d98ab379b7f0ae3db455e7782e50f` (o mesmo pin do editor V2 standalone).
**Data da pesquisa:** 2026-12-04. **Idioma:** pt-BR.
**Método:** leitura direta do código-fonte do PKSM-Core nesse commit (via arquivos raw
no GitHub), dos arquivos locais do editor V2 (`~/workspace/pokemon-save-editor-pksmcore/`)
e do documento de API de scripts do PKSM (`~/workspace/pokemon-save-editor-pksmfull/docs/api-scripts-pksm.md`).
Nada foi clonado, compilado ou enviado ao GitHub nesta pesquisa.

> **Regra deste documento:** só está afirmado aqui o que foi confirmado no código lido.
> O que não pôde ser confirmado está marcado como **A CONFIRMAR** na seção 7 — nunca
> trate esses itens como fato na implementação.

---

## 0. Resumo executivo — o que muda no desenho do app

1. **Construir o PKX nativamente em cada geração. NÃO converter.**
   O core tem `Sav::transfer()` / `convertToG*()`, mas a conversão **destrói a build**:
   `PK2::convertToG7()` gera PID e encryption constant aleatórios, sorteia só 3 IVs
   perfeitos (5 p/ Mew/Celebi), força habilidade oculta por padrão, remove Dizzy Punch
   e ajusta o shiny mexendo no PID (`source/pkx/PK2.cpp`). `PK2::convertToG1()` descarta
   o item segurado (vira `catchRate`) e zera golpes acima do máximo da Gen 1. Ou seja:
   converter um PK6/PK7 pronto para Gen 1/2/4/5 não clona a build — cria outro Pokémon.
   O homebrew precisa de **um construtor de PKX por geração** (`PKX::getPKM(gen, nullptr, len)`
   + setters daquela geração), com a build canônica (espécie, forma, nível, nature,
   habilidade, item, golpes, IVs/EVs, shiny, gênero) traduzida para o formato de destino.
2. **A porta de compatibilidade ("vitrine") já existe no core — usar ela, não reinventar.**
   `Sav::availableSpecies()`, `availableMoves()`, `availableItems()`,
   `availableAbilities()`, `availableBalls()` e `Sav::formCount()` (todos em
   `include/sav/Sav.hpp`, alimentados por `VersionTables` por `GameVersion`) são os
   mesmos conjuntos que o PKSM original consulta em `sav_check_value()`. E
   `Sav::invalidTransferReason()` (`source/sav/Sav.cpp`) devolve o motivo exato da
   recusa: `MOVE`, `SPECIES`, `FORM`, `ABILITY`, `ITEM` ou `BALL`. O gate de vitrine do
   clone deve chamar essas funções **antes de escrever qualquer byte** e recusar com a
   mensagem correspondente.
3. **O `.bak` NÃO pode ficar na mesma pasta do `main` do Checkpoint.**
   O guia do Checkpoint (Project Pokémon) exige que a pasta de onde se importa o save
   contenha **somente o arquivo `main`** — "There cannot be other files in the same
   folder your import from (such as `main.bak`)". O V2 guarda o `.bak` ao lado do
   `main` (`savefile_backup()` em `source/savefile.c` faz `main.bak` na mesma pasta),
   o que pode atrapalhar o restore no Checkpoint. No Pokémon Cloner o backup vai para
   uma pasta própria, ex.: `sdmc:/3ds/PokemonClone/backups/<jogo>/<slot>/main.bak`.
   (Ver seção 3.1.)
4. **Gen 2: nature e nível são a mesma variável.** `PK2::nature()` retorna
   `experience() % 25` e `PK2::nature(v)` **reescreve a EXP**
   (`experience() - (experience() % 25) + v`), o que pode até derrubar o nível em 1
   nos níveis baixos (`source/pkx/PK2.cpp`). Não existe "escolher nature livremente"
   em Gen 2: a nature é consequência da EXP. O construtor Gen 2 tem que calcular a EXP
   diretamente (fórmula na seção 1.3.2) e verificar `level()` depois — ou a build sai
   com nature/nível diferente do anunciado.
5. **Gen 1/2: o setter de caixa falha em silêncio.** `Sav1::pkm(box, slot)` (e o
   equivalente Gen 2) **retorna sem fazer nada** se `slot >= maxPkmInBox`, sem código
   de erro (`source/sav/Sav1.cpp`). O shim tem que validar os limites
   (`maxBoxes()` × `maxPkmInBox`) **antes** de chamar, e a verificação pós-escrita
   (seção 3.3) é o que detecta esse caso — sem ela, o app diria "OK" sem ter clonado nada.
6. **O V2 não registra o clone na Pokédex — o Pokémon Cloner deve registrar.**
   `pksmcore_clone_build()` (`source/pksmcore_wrap.cpp`) nunca chama `Sav::dex(pk)`.
   No PKSM original, `sav_inject_pkx()` chama `save->dex()` sozinho. Sem isso o Pokémon
   clonado existe no time/caixa mas não aparece como "capturado" na Pokédex do save.
   Chamar `sav->dex(pk)` depois de injetar (todas as gerações implementam `dex()`; em
   Gen 1 ela marca visto + capturado) — é seguro porque `dex()` ignora espécies
   indisponíveis e ovos.
7. **Gen 1/2: o idioma do save muda o tamanho do PKX.**
   `PK1`: 69 bytes INT / 59 bytes JPN; `PK2`: 73 bytes INT / 63 bytes JPN
   (`JP_LENGTH_WITH_NAMES` / `INT_LENGTH_WITH_NAMES`). O construtor tem que passar o
   comprimento certo para `PKX::getPKM()` conforme o save seja japonês ou não, senão o
   core devolve `nullptr` e o clone falha (ou pior: monta um PKX do tamanho errado).
8. **Em Gen 4/5 o save tem DUAS cópias e só a ativa é editada.**
   `Sav4::GBO()/SBO()` escolhem a cópia ativa pelos contadores (`source/sav/Sav4.cpp`);
   `resign()` recalcula os checksums só da cópia ativa. A cópia de reserva fica com os
   dados antigos — isso é normal e seguro (o jogo carrega a cópia de maior contador),
   mas significa que **não existe "o jogo restaura sozinho a cópia antiga" como rede de
   segurança para um clone errado**: se a cópia ativa for regravada com checksums
   válidos, o jogo a aceita. O `.bak` continua sendo a única rede de segurança.
9. **Gen 1/2: `checksumsValid()` verifica pouco — e isso é normal.**
   Em Gen 1 só a soma dos dados principais é verificada; em Gen 2 só o checksum
   primário (o secundário "routinely" fica desatualizado em cartuchos reais, segundo o
   comentário do próprio core). Não trate "checksum secundário inválido" como save
   corrompido em Gen 2, e não confie só em `checksumsValid()` para validar Gen 1/2:
   a verificação pós-escrita por releitura (espécie/nível/shiny) é obrigatória.
10. **O core nunca escreve no cartão — o app é quem grava o arquivo.**
    `Sav` edita um buffer em memória; `finishEditing()` só "re-assina" o buffer.
    Toda a segurança da escrita em disco (arquivo temporário + renomear, checar tamanho
    após gravar) é responsabilidade do app, não do core (seção 4.8).

---

## 1. O caminho EXATO de clonagem/injeção no PKSM-Core

### 1.1 Abertura e reconhecimento do save — `Sav::getSave()`

Fonte: `source/sav/Sav.cpp` (`Sav::getSave`, `Sav::buildSave`, `Sav::checkGBType`,
`Sav::checkDSType`, `Sav::isValidDSSave`), `include/sav/Sav.hpp`.

1. O app lê o arquivo de save do Checkpoint para um buffer (`malloc` + `fread`, como
   `savefile_load()` em `source/savefile.c` do V2) e chama
   `pksm::Sav::getSave(shared_ptr<u8[]>, tamanho)`.
2. `getSave()` tenta `buildSave()` pelo **tamanho exato** do buffer. Se falhar, tenta
   `recognizeSaveLayout()` (o arquivo pode ser um save embrulhado por emulador, flash
   cart ou dumper — o embrulho fica no buffer e é devolvido intacto; só o miolo é
   interpretado). Se nada reconhecer, retorna `nullptr` → o app recusa com
   "save não reconhecido" (no V2, erro `-5`).
3. `buildSave()` por tamanho:
   - `0x65600` → `SavXY`; `0x76000` → `SavORAS`; `0x6BE00` → `SavSUMO`;
     `0x6CC00` → `SavUSUM`.
   - `SaveSize::DS` (512 KiB, `0x80000`) → `checkDSType()`: procura os identificadores
     de bloco de DP (`0xC100`), Pt (`0xCF2C`) e HGSS (`0xF628`) — inclusive na segunda
     cópia (`+ 0x40000`) — e, se não achar, testa os checksums CCITT-16 dos blocos de
     BW (`0x24000-0x100`) e B2W2 (`0x26000-0x100`). Se nenhum bater, `nullptr`.
   - `SaveSize::GBA` → `checkGBAType()` (não é nosso escopo — Gen 3 não está no
     homebrew, mas o core a reconhece; o app deve recusar Gen 3 explicitamente).
   - `SaveSize::GB_INT` / `SaveSize::GB_JPN` (saves de 32 KiB do Virtual Console) →
     `checkGBType()`: primeiro `Sav2::getVersion()` (procura as listas de time/caixa
     nos offsets de Gold/Silver/Crystal, INT/JPN/KOR); se não for Gen 2, testa
     `Sav1::isValid()` (listas de time e da caixa atual terminadas em `0xFF` nos
     offsets INT ou JPN) e `Sav1::getVersion()` (sempre `Game::RGB` — o core admite
     que nem o PKHeX tenta distinguir Red/Blue/Yellow: *"not even PKHeX tries to do better"*).
4. **Consequência de desenho:** a fonte da verdade sobre "qual jogo é este save" é o
   `Sav` construído (`sav->generation()`, `sav->version()`), **não o nome da pasta do
   Checkpoint**. O V2 confia no title ID dos 16 primeiros caracteres da pasta
   (`game_by_title()` em `source/savefile.c`) e bloqueia o clone se ele for
   desconhecido. No Pokémon Cloner, Gen 1/2 (VC) e Gen 4/5 (DS) têm pastas do Checkpoint
   com nomes que não seguem o padrão dos títulos 3DS — o app deve identificar o jogo
   pelo `Sav` e usar o nome da pasta só como rótulo de exibição. Se `getSave()` retornar
   `nullptr`, nada é escrito e nada é clonado.

### 1.2 Construção do PKX — um construtor por geração

Fonte: `include/pkx/PKX.hpp` (`PKX::getPKM`, `partyClone`), `include/pkx/PK1.hpp`,
`PK2.hpp`, `PK4.hpp`, `PK5.hpp`, `PK6.hpp`/`PK7.hpp` (via o shim do V2),
`source/pkx/PKX.cpp` (`partyClone`, `expTable`).

`PKX::getPKM(gen, nullptr, comprimento)` devolve um PKX **zerado** do comprimento
certo; `getPKM` retorna `nullptr` se o comprimento não for válido para aquela
geração (para Gen 1/2, só aceita `JP_LENGTH_WITH_NAMES` / `INT_LENGTH_WITH_NAMES` ou
`data == nullptr`, caso em que cria com o comprimento padrão INT). Os campos são
então preenchidos com os setters tipados do core — nunca escrevendo bytes à mão.

**Tabela de formatos (confirmado nos headers do core):**

| Geração | Classe | Caixa (bytes) | Time (bytes) | Limite de espécies | Caixas × slots |
|---|---|---|---|---|---|
| 1 | `PK1` | 33 | 44 | Mew (151) | INT 12 × 20; JPN 8 × 30 |
| 2 | `PK2` | 32 | 48 | Celebi (251) | INT 14 × 20; JPN 9 × 30 |
| 4 | `PK4` | 136 | 236 | Arceus (493) | 18 × 30 |
| 5 | `PK5` | 136 | 220 | Genesect (649) | 24 × 30 |
| 6 | `PK6` | 232 | 260 | 721 | 31 × 30 |
| 7 | `PK7` | 232 | 260 | 807 | 32 × 30 |

Tamanhos de PK6/PK7 confirmados pelo shim do V2 (`source/pksmcore_wrap.cpp`: "PKM
zerado de 232 bytes (caixa); o setter do time expande para 260 via `partyClone()`")
e pelo documento de API de scripts. Caixas: `Sav1::maxBoxes()` (`source/sav/Sav1.cpp`:
JPN 8 / INT 12), `Sav2::maxBoxes()` (`source/sav/Sav2.cpp`: JPN 9 / INT 14),
`Sav4.hpp` (18), `Sav5.hpp` (24), `Sav6.hpp` (31), `Sav7.hpp` (32).

**O que cada geração TEM e NÃO TEM (o que muda no construtor):**

| Campo / mecânica | Gen 1 (`PK1`) | Gen 2 (`PK2`) | Gen 4 (`PK4`) | Gen 5 (`PK5`) | Gen 6/7 (`PK6`/`PK7`) |
|---|---|---|---|---|---|
| Habilidade | não existe (`ability()` = `None`, `setAbility()` vazio) | não existe (idem) | existe (`abilityNumber` 0/1, `setAbility`, `hiddenAbility`) | existe (0/1/2) | existe (0/1/2) |
| Nature | não existe no jogo (ver §1.3.2) | **derivada da EXP** (`EXP % 25`) | do PID | do PID | do PID |
| IVs | DVs 0–15 (`maxIV() = 0xF`) | DVs 0–15 | 0–31 | 0–31 | 0–31 |
| EVs | "stat exp" u16 por stat, 0–65535, sem teto total (`maxEV() = 0xFFFF`, `maxEVTotal() = 0xFFFFFFFF`) | idem Gen 1 | 0–252 por stat, total 510 | idem Gen 4 | idem Gen 4 |
| PID / encryption constant | não existe (`PID() = 0`) | não existe | existe | existe | existe |
| SID | não existe (`SID() = 0`) | não existe | existe | existe | existe |
| Item segurado | não existe (o byte `heldItem2` só serve p/ transferência p/ Gen 2; em Gen 1 ele é o `catchRate`) | existe (`heldItem2`, IDs Gen 2) | existe (IDs nacionais) | existe | existe |
| Ball | sempre Poké Ball (`ball()` = `Poke`, setter vazio) | sempre Poké Ball | existe | existe | existe |
| Formas | nenhuma (`alternativeForm()` = 0) | só Unown (28 formas) | existe (`formCount` via Personal) | existe | existe |
| Met (local/data/nível) | não existe (tudo retorna 0 / vazio) | `catchData`: local (7 bits), nível (6 bits), gênero do OT, hora do dia; `pkrs` existe | existe (`metDate`, `metLocation`, `metLevel`) | existe | existe |
| Shiny | não existe no jogo (ver §1.3.2) | **derivado dos DVs** (ver §1.3.2) | via PID (`shiny()` gera PID válido) | via PID | via PID (`getRandomPID`) |
| Gênero | existe (derivado dos DVs/personal) | existe | existe | existe | existe |
| Ovo | sempre falso | existe | existe | existe | existe |
| Amizade base | `baseFriendship()` via `PersonalRGBY` | fixa em 70 (`baseFriendship() = 70`) | via `PersonalDPPtHGSS` | via `PersonalBWB2W2` | via `PersonalXYORAS` / `PersonalSMUSUM` |
| Checksum do PKM | não há | não há | `refreshChecksum()` (CCITT-16 dos blocos) | idem | idem |
| Criptografia | nenhuma (`decrypt/encrypt` vazios) | nenhuma | shuffle + xor por PID/EC | idem | idem |

**Dados Personal (tabelas do core):** o core lê as tabelas de espécies em tempo de
execução de `romfs:/personal/` (`include/PKSMCORE_CONFIG.h` do V2): `personal1`
(`PersonalRGBY`), `personal2` (`PersonalGSC`), `personal4` (`PersonalDPPtHGSS`),
`personal5` (`PersonalBWB2W2`), `personal6` (`PersonalXYORAS`), `personal7`
(`PersonalSMUSUM`) — 12 arquivos no total (`personal1`…`personal9a`). Sem o arquivo
da geração, `readPersonal()` lança `std::runtime_error("Could not open personal file...")`.
O shim do V2 captura a exceção e devolve erro (o app restaura o `.bak` e nada é
clonado). **O Pokémon Cloner precisa embarcar no mínimo `personal1, personal2,
personal4, personal5, personal6, personal7`** (o V2 copia os 12 — manter igual).
Sem `personal4`/`personal5`, nenhum clone Gen 4/5 funciona; sem `personal1`/`personal2`,
nenhum clone Gen 1/2 funciona — e a falha é silenciosa para o usuário se o app não
distinguir "falta personal" de "falha genérica" (ver §4.9).

### 1.3 Preenchimento dos campos — ordem e regras

O fluxo do V2 (`pksmcore_clone_build()` em `source/pksmcore_wrap.cpp`) é o modelo
para Gen 6/7 e deve ser replicado por geração, com as adaptações abaixo. A ordem
importa porque alguns setters dependem de campos já definidos.

#### 1.3.1 Gen 6/7 (referência — já funciona no V2)

1. `seedRand(seed)` (seed = `svcGetSystemTick()` no V2) — alimenta o RNG do core.
2. `pk = PKX::getPKM(gen, nullptr, 232)` (caixa; 232 bytes).
3. `encryptionConstant(randomNumber(1, 0xFFFFFFFF))`.
4. `species()`, `TID(sav->TID())`, `SID(sav->SID())`, `version(sav->version())`,
   `nature()`, `gender()`, `alternativeForm()`.
5. `setAbility(ability_slot)` — o slot (0/1/2) resolve a habilidade pela tabela
   Personal da espécie/forma; o ID da habilidade na lista é só referência (o V2
   documenta isso; ex.: Gengar é Levitate em Gen 6 e Cursed Body em Gen 7 no mesmo
   slot 0).
6. `shiny(bool)` — **só depois** de espécie, TID/SID, versão, nature, gênero, forma e
   `abilityNumber` estarem definidos, porque usa `getRandomPID()` com todos eles
   (`PKX::getRandomPID`, `include/pkx/PKX.hpp`).
7. `level(n)` — calcula a EXP pela taxa de crescimento do Personal
   (`expTable` em `source/pkx/PKX.cpp`).
8. Golpes: `move(i)`, `healPP(i)` (PP máximo pela tabela do core), `PPUp(i, 0)`.
9. `iv(stat)` / `ev(stat)` nos 6 stats (ordem HP, Atk, Def, Spe, SpA, SpD).
10. `heldItem()`, `ball(Poke)`, `metDate(hoje)`, `metLevel(nível)`, `metLocation(0)`.
11. OT herdado do save: `otName(sav->otName())`, `otGender(sav->gender())`,
    `otFriendship(pk->baseFriendship())`, `language(sav->language())`,
    `country/region/consoleRegion` — **só existem em `PK6`/`PK7`, não na base `PKX`**
    (cast para `PK6*`/`PK7*` conforme a geração, como faz o V2).
12. `currentHandler(PKXHandler::OT)`; `nicknamed` fica falso (buffer zerado) — o jogo
    mostra o nome da espécie no idioma do save.

#### 1.3.2 Gen 1/2 — o que muda (tratamento especial obrigatório)

- **Sem habilidade, sem nature armazenada, sem PID, sem SID, sem Ball, sem item
  (Gen 1).** Os setters correspondentes são no-ops no core (`PK1.hpp`/`PK2.hpp`:
  `ability()` retorna `None`, `PID()` retorna 0, `ball()` retorna `Poke`). A build
  canônica tem que ser **reduzida** para o formato: espécie, nível, golpes, DVs,
  stat-exp, gênero, OT/TID herdados, apelido = nome da espécie. Nature, habilidade,
  item (Gen 1) e Ball **não entram no Pokémon** — a UI deve mostrar isso
  ("não existe nesta geração"), não fingir que foram aplicados.
- **DVs, não IVs.** `iv()` aceita 0–15 (`maxIV() = 0xF`). Uma build competitiva com
  IVs 31 vira DV 15 (o máximo); IVs intermediários precisam de mapeamento explícito
  (ex.: IV 31 → DV 15; IV 30 → DV 15 ou 14 — **decidir e documentar na lista**;
  não deixar o core truncar silenciosamente sem o usuário saber).
- **Stat exp, não EVs.** `ev()` é u16 (0–65535) por stat, sem teto de 510. O valor
  competitivo (ex.: 252 EVs) tem que ser convertido para stat exp (o jogo usa
  `sqrt(statExp)` no cálculo — `PK2::statImpl()` faz `min(255, ceil(sqrt(ev))) >> 2`).
  Recomendação: stat exp = 65535 nos stats com EV > 0 e 0 nos demais (máximo
  permitido), ou mapear EV 252 → 65535 e EV 0 → 0. **Não copiar o número 252 para o
  campo de stat exp** (252 de stat exp é quase nada).
- **Shiny em Gen 2 = DVs fixos.** `PK2::shiny()` é verdadeiro quando
  `DEF == 10 && SPD == 10 && SPATK == 10 && (ATK & 0x02) == 0x02`
  (`source/pkx/PK2.cpp`); `shiny(true)` força `DEF/SPD/SPATK = 10` e `ATK = 7`;
  `shiny(false)` põe `ATK = 8`. Consequência: **um build shiny em Gen 2 tem os DVs
  travados** (HP DV sai 8, pela regra dos bits baixos). Se a build pede shiny + DVs
  diferentes, os DVs shiny vencem — a UI deve avisar, e a verificação pós-clone deve
  conferir os DVs resultantes, não os da lista.
- **Shiny em Gen 1 não existe no jogo.** O jogo não mostra nem usa shiny; a condição
  de shiny só passa a existir se o Pokémon for transferido (Poké Transporter deriva o
  shiny dos DVs). **A CONFIRMAR** no código (`PK1::shiny()` em `source/pkx/PK1.cpp`
  não foi lido nesta pesquisa): se o core aplicar a mesma regra de DVs, documentar
  que "shiny" em Gen 1 só tem efeito numa futura transferência. Não prometer shiny
  em Gen 1 na UI.
- **Nature em Gen 2 = EXP % 25.** `PK2::nature()` retorna `Nature(experience() % 25)`
  e `PK2::nature(v)` faz `experience(experience() - (experience() % 25) + v)`
  (`source/pkx/PK2.cpp`). `level(v)` põe a EXP no mínimo da tabela daquele nível
  (`experience(expTable(v-1, expType))`). Logo:
  - a nature "natural" de um nível é `expTable(nível-1, taxa) % 25`, fixa por
    espécie+nível — **não é escolhível livremente**;
  - para impor uma nature, o construtor deve calcular a EXP diretamente:
    `EXP = expTable(nível-1) + ((nature - expTable(nível-1)) % 25 + 25) % 25`,
    e **só aceitar se `EXP < expTable(nível)`** (senão o Pokémon subiria de nível).
    Em níveis baixos a janela pode ser menor que 25 e a nature desejada pode ser
    impossível naquele nível — nesse caso a build é vitrine para aquele nível (ou a
    nature fica como "a que sair", avisado na UI);
  - **nunca** chamar `level()` e depois `nature()` na ordem ingênua: `nature(v)` pode
    baixar a EXP em até 24 pontos e derrubar o nível em 1 (ex.: nível 2, taxa
    média-rápida, EXP 8 → nature 0 põe EXP 0 → nível 1). Ordem correta em Gen 2:
    calcular a EXP final pela fórmula acima, chamar `experience(EXP)` uma vez e
    verificar `level() == nível desejado`.
  - Nature em Gen 1: **A CONFIRMAR** (`PK1::nature()` não foi lido); o jogo não usa
    nature de qualquer forma — ignorar na build Gen 1.
- **Item em Gen 2 usa IDs Gen 2** (`heldItem2()`), não IDs nacionais. As listas têm
  que carregar o ID Gen 2 do item (ou o homebrew converte nacional → Gen 2 com
  `ItemConverter::nationalToG2()`, usado pelo próprio core em
  `Sav::invalidTransferReason()`). Item sem equivalente em Gen 2 → build vitrine
  (ou item removido, avisado). Em Gen 1 não há item segurado: o item da build é
  descartado (avisar na UI).
- **Met em Gen 2 é `catchData`** (2 bytes): local (7 bits), nível de encontro
  (6 bits — **só cabem valores 0–63**; um clone nível 100 guarda met level 36, por
  truncamento `& 0x3F`), gênero do OT (1 bit) e hora do dia (2 bits, só Crystal).
  É cosmético, mas o construtor deve preencher `metLocation`/`metLevel`/`otGender`
  e não assumir que nível 100 cabe no campo.
- **Tamanho do PKX depende do idioma.** Gen 1: 69 bytes INT / 59 JPN; Gen 2: 73 INT /
  63 JPN. O save japonês usa nomes de 6 caracteres e caixas de 30; o internacional,
  11 caracteres e caixas de 20. O construtor lê `sav->language()` (e o flag `japanese`
  do `Sav1`/`Sav2`, derivado da validade das listas nos offsets JPN) e passa o
  comprimento correspondente a `getPKM()`. OT/nickname: o core escreve os arrays de
  nomes separados (`boxOtNameOffset`/`boxNicknameOffset`); se o idioma do PKX
  divergir do idioma do save, `Sav1::pkm()`/`Sav2::pkm()` substituem o apelido pelo
  nome da espécie localizado em maiúsculas e o OT por "TRADE"/`0x5D 0x50` — ou seja,
  **o clone deve nascer no idioma do save** (OT herdado, nickname = nome da espécie
  naquele idioma), nunca em outro idioma.
- **Gen 1: `version()` é sempre `RD`** no core (`Sav1.hpp`: *"not even PKHeX tries to
  do better"*); gênero do treinador sempre masculino; não há SID, país, região,
  idioma de console. O construtor Gen 1 não deve tentar preencher esses campos.

#### 1.3.3 Gen 4/5 — o que muda

- Formato moderno (PID, nature, habilidade, EVs 0–252/total 510, IVs 0–31, item
  nacional, Ball, met completo), mas com os limites da geração:
  `PK4::FORMAT_SPECIES_LIMIT = Arceus` (493), `PK5::FORMAT_SPECIES_LIMIT = Genesect`
  (649); tabelas Personal `PersonalDPPtHGSS` / `PersonalBWB2W2`.
- **Habilidade oculta (slot 2):** existe em Gen 5 (`PK5::hiddenAbility()`); em Gen 4
  o conceito não existia no jogo original. `PK4` declara `hiddenAbility()` no core,
  mas **A CONFIRMAR** o que `PersonalDPPtHGSS::ability(espécie, 2)` devolve e se
  `setAbility(2)` em Gen 4 produz uma habilidade válida no jogo. Regra segura até
  confirmar: **em Gen 4, slot 2 = vitrine** (ou mapear para o slot 0/1 da build,
  avisando). Em Gen 5, slot 2 é permitido.
- **Golpes HM:** `PK4` lista os 8 HMs banidos de transferência (`Cut, Fly, Surf,
  Strength, Whirlpool, Rock Smash, Waterfall, Rock Climb`). Um clone Gen 4 com HM
  funciona no save, mas não pode ser transferido depois. Não é risco de corrupção;
  é restrição de lista (evitar HMs nas builds Gen 4, ou avisar).
- **Sem país/região/console no save:** `Sav4`/`Sav5` devolvem 0 e ignoram escrita
  para `country()`/`subRegion()`/`consoleRegion()` (`Sav4.hpp`/`Sav5.hpp`). O
  construtor Gen 4/5 **não** faz o cast `PK6*`/`PK7*` do V2 (não existem esses
  campos em `PK4`/`PK5`).
- **Formas:** Gen 4 tem Rotom, Deoxys, Giratina, Shaymin, Wormadam, etc.; Gen 5
  acrescenta as formas Therian, Kyurem, Keldeo, Meloetta, etc. O gate é
  `Sav::formCount(espécie)` — forma >= contagem → vitrine (é exatamente o que
  `invalidTransferReason()` verifica, com as exceções de Scatterbug/Spewpa/Vivillon
  e Mothim/Burmy).

### 1.4 Injeção no time ou na caixa

Fonte: `Sav6::pkm()` / `Sav7::pkm()` (`source/sav/Sav6.cpp`, `source/sav/Sav7.cpp`),
`Sav4::pkm()` (`source/sav/Sav4.cpp`), `Sav5::pkm()` (`source/sav/Sav5.cpp`),
`Sav1::pkm()` (`source/sav/Sav1.cpp`), `PKX::partyClone()` (`source/pkx/PKX.cpp`).

- **Caixa (todas as gerações):** `sav->pkm(pk, caixa, slot, false)` — `false` =
  sem lógica de troca (`applyTrade`). O core clona o PKX (`pk.clone()`), **criptografa
  antes de copiar** (`pkm->encrypt()` — o comentário do core é explícito: *"Box slots
  are stored encrypted; the game decrypts on read, so plaintext becomes a Bad Egg"*),
  e copia só os bytes de caixa (`subspan(0, BOX_LENGTH)`). Se o PKX for de geração
  diferente da do save, o setter **não faz nada** (o `if (pk.generation() == ...)` falha
  em silêncio) — mais um motivo para a verificação pós-escrita e para o construtor
  por geração. `dex(pk)` deve ser chamado depois (ver §0.6).
- **Time (Gen 4–7):** `sav->pkm(pk, slot)` — o core faz `pk.partyClone()`,
  criptografa e copia os bytes de time. `partyClone()` (`source/pkx/PKX.cpp`): se o
  PKX já for de time, só clona; senão, cria um PKX novo do comprimento de time da
  geração, copia os bytes de caixa e chama `updatePartyData()` (recalcula HP atual e
  os 6 stats de batalha a partir de base + IV + EV + nível). **O setter do time não
  atualiza a contagem do time** — o V2 ajusta `sav->partyCount(slot+1)` quando o slot
  está além da contagem atual (`source/pksmcore_wrap.cpp`). O Pokémon Cloner deve
  fazer o mesmo em Gen 4–7 (e recusar slot ocupado sem confirmação dupla — ver §3.4).
- **Time (Gen 1/2):** `Sav1::pkm(pk, slot)` / equivalente Gen 2 — se o slot estiver
  além da contagem, preenche os intervalos com `emptyPkm()` (recursivo) e ajusta
  `partyCount(slot+1)` sozinho; escreve os bytes de time + os arrays de OT/apelido
  (com a regra de idioma da §1.3.2). `finishEditing()` depois chama `fixParty()`,
  que reordena, reconstrói a lista de espécies do time + terminador `0xFF` e a contagem.
- **Caixa (Gen 1/2):** `Sav1::pkm(pk, caixa, slot, false)` — igual ao time, mas
  ajusta `boxCount(caixa)` e define `boxLevel(nível)`; **retorna em silêncio se
  `slot >= maxPkmInBox`** (sem erro!). `finishEditing()` chama `fixBoxes()`, que
  reconstrói a lista de espécies de cada caixa + terminador `0xFF` + contagem. Ou
  seja: em Gen 1/2 o app pode pedir "primeiro slot livre" varrendo `pkm(caixa, slot)`
  até achar `species() == None` (o getter devolve `emptyPkm()` quando
  `slot >= boxCount`), e o setter estende a contagem sozinho — mas o app tem que
  validar `slot < maxPkmInBox` e `caixa < maxBoxes()` antes, porque fora disso o
  core ignora a escrita.
- **Ordem obrigatória:** construir o PKX → validar compatibilidade (§2.2) →
  `sav->pkm(...)` → `sav->dex(pk)` → `sav->finishEditing()` → `sav->checksumsValid()`
  → gravar o arquivo → reler e verificar (§3.3). Nunca gravar o arquivo antes de
  `finishEditing()` + `checksumsValid()`.

### 1.5 O que `finishEditing()` recalcula — por geração

`finishEditing()` é virtual em `Sav` (`include/sav/Sav.hpp`) e cada classe faz o
seu "re-sign". `beginEditing()` é vazio em todas as gerações do escopo (não há
etapa de descriptografia prévia — os PKMs de caixa são criptografados
individualmente na escrita, §1.4).

| Geração | `finishEditing()` | O que é recalculado | Fonte |
|---|---|---|---|
| 1 | `Sav1::finishEditing()` | Corrige timer travado (255h59m59s); `fixBoxes()` + `fixParty()` + `fixItemLists()` (listas de espécies + `0xFF` + contagens); descarrega a caixa atual nas caixas armazenadas (e vice-versa se a caixa mudou); marca caixas como inicializadas se houver Pokémon; checksums `diff8` de cada caixa + soma dos dados principais + somas dos bancos 2 e 3 | `source/sav/Sav1.cpp` |
| 2 | `Sav2::finishEditing()` | `fixBoxes()` + `fixParty()` + `fixItemLists()`; descarrega a caixa atual; checksum `bytewiseSum16` (little-endian) do bloco principal, escrito nas **duas** cópias (`OFS_CHECKSUM_ONE` e `OFS_CHECKSUM_TWO`) — "a cópia secundária nunca é usada, desde que o checksum da primária esteja certo" | `source/sav/Sav2.cpp` |
| 4 | `Sav4::finishEditing()` = `resign()` | 2 checksums **CCITT-16**: bloco General + bloco Storage, **só da cópia ativa** (escolhida por `GBO()`/`SBO()` pelos contadores maior/menor) | `source/sav/Sav4.cpp` |
| 5 | `Sav5::finishEditing()` = `resign()` (`SavBW::resign()` / `SavB2W2::resign()`) | **70 blocos CCITT-16** (`blockOfs`/`lengths`), cada um escrito em `chkofs[i]` **e** no espelho `chkMirror[i]` | `source/sav/SavBW.cpp` |
| 6 | `Sav6::finishEditing()` = `resign()` (`SavXY::resign()` / `SavORAS::resign()`) | **55 blocos CCITT-16** (`chkofs`/`chklen`), tabela em `0x6541A` (XY) | `source/sav/SavXY.cpp`, `include/sav/Sav6.hpp` |
| 7 | `Sav7::finishEditing()` = `resign()` (`SavSUMO::resign()` / `SavUSUM::resign()`) | **39 blocos CRC-16** + **SHA-256 da tabela de checksums** (`0x6CA00`, `0x150`) + **assinatura memecrypto** em `0x6C100` (`memecrypto_sign`); antes de assinar, zera a região de assinatura dentro dos blocos do tipo 36 (`chkofs[i]+0x100`, `0x80` bytes) | `source/sav/SavUSUM.cpp`, `include/sav/Sav7.hpp` |

Detalhes que importam:

- **Gen 7 é a única com assinatura criptográfica** (memecrypto, do submódulo
  `memecrypto` do core — o Makefile do V2 já o compila). Sem o `resign()` correto o
  jogo recusa o save ("save corrompido"). O V2 já faz isso certo; o Pokémon Cloner
  herda o mesmo caminho.
- **Gen 6 não tem assinatura** — só os 55 CRCs. Um save Gen 6 com CRCs certos é
  aceito; não há "segunda camada" para falhar.
- **Gen 4/5: a cópia de reserva NÃO é re-assinada.** Se o jogo um dia carregar a
  cópia de reserva (só acontece se a cópia ativa estiver ilegível), o clone some —
  não corrompe. O app não deve tentar "sincronizar" as duas cópias à mão.
- **Gen 1/2: `finishEditing()` mexe em estrutura, não só em checksum.** Ele
  reconstrói listas, contagens e descarrega a caixa atual. Isso significa que
  **chamar `finishEditing()` duas vezes seguidas sem `beginEditing()` no meio é
  seguro** (é idempotente na prática), mas que o app não deve escrever bytes
  "extras" no buffer entre `pkm()` e `finishEditing()` esperando que sobrevivam —
  o `fixBoxes()`/`fixParty()` pode reordenar e reescrever listas.
- **Checksum individual do Pokémon:** `PK4`/`PK5`/`PK6`/`PK7` têm
  `refreshChecksum()`; o checksum do PKM é recalculado quando o core criptografa o
  Pokémon na injeção (`encrypt()`), não pelo `finishEditing()` do save. Por isso
  nunca se escreve um PKX em texto claro num slot de caixa (§1.4).

### 1.6 O que `checksumsValid()` verifica — por geração (e o que NÃO verifica)

| Geração | `checksumsValid()` verifica | NÃO verifica (limitação) | Fonte |
|---|---|---|---|
| 1 | Só a soma `diff8` dos dados principais (`OFS_MAIN_DATA_SUM`) | As somas das caixas (bancos 2/3) — o comentário do core: *"Only the main data sum determines validity; the bank box sums are not part of it"* | `source/sav/Sav1.cpp` |
| 2 | Só o checksum primário (`OFS_CHECKSUM_ONE`) | O checksum secundário — *"Primary checksum only; real carts routinely carry a stale secondary copy"* | `source/sav/Sav2.cpp` |
| 4 | Os 2 CCITT-16 (General + Storage) da cópia ativa | A cópia de reserva | `source/sav/Sav4.cpp` |
| 5 | Os 70 CCITT-16 em `chkofs` | O espelho `chkMirror` (o `resign` escreve nos dois, mas a validação lê só `chkofs`) | `source/sav/SavBW.cpp` |
| 6 | Os 55 CCITT-16 | Nada além dos CRCs (não há assinatura) | `source/sav/SavXY.cpp` |
| 7 | Os 39 CRC-16 (com a limpeza da região de assinatura nos blocos 36) | **A assinatura memecrypto em si** (só os CRCs são conferidos) | `source/sav/SavUSUM.cpp` |

Consequências para o app:

- `checksumsValid() == true` **depois** de `finishEditing()` prova que o resign
  escreveu checksums coerentes com o conteúdo — é a auto-verificação que o V2 já
  faz (`finishAndVerify()` em `source/pksmcore_wrap.cpp`). É necessária, mas não
  prova que o Pokémon clonado está correto — por isso existe a verificação por
  releitura (§3.3).
- `checksumsValid() == false` **na abertura** (antes de qualquer edição) significa
  que o save já estava inconsistente. O V2 só mostra um aviso e deixa continuar. No
  Pokémon Cloner, a regra deve ser mais dura: **recusar o clone** e orientar o
  restore (ver §3.2) — clonar por cima de um save já inconsistente mistura dois
  problemas e tira a utilidade do `.bak` como "último estado bom conhecido".
- Em Gen 1, um save pode ter `checksumsValid() == true` e ainda assim ter uma caixa
  com soma errada (não verificada). A verificação por releitura (§3.3) cobre isso.

---

## 2. O mesmo caminho no PKSM original (scripts) — e por que o clone-only é mais seguro

Fonte: `~/workspace/pokemon-save-editor-pksmfull/docs/api-scripts-pksm.md`
(verificado no PKSM commit `9cad156` e no PKSM-Scripts commit `9b744f7`).

### 2.1 O fluxo por scripts (picoC)

1. O script recebe `*argv[0]` = versão do jogo e mapeia para `enum Generation`
   (`GEN_ONE`…`GEN_EIGHT`; Gen 9 é rejeitada por `checkGen`).
2. `pkx_generate(data, espécie)` — cria um Pokémon padrão **no formato da geração
   do save carregado**, com OT/TID/SID padrão do `config.json` do PKSM (não do save).
3. `pkx_set_value(data, gen, CAMPO, ...)` para cada campo: `LEVEL`, `NATURE`,
   `ABILITY` (**ID da habilidade, não o slot** — não há campo de slot na API),
   `ITEM`, `MOVE`/`PP` (com `max_pp()`), `IV_*`, `EV_*`, `SHINY`, `FORM`, `GENDER`,
   `NICKNAMED`, etc. Não existe campo `EXP` — o nível é o único controle.
4. `sav_box_decrypt()` → `sav_inject_pkx(data, gen, caixa, slot, 0)` →
   `sav_box_encrypt()`. O `sav_inject_pkx()` faz três coisas no código
   (`3ds/source/picoc/pksm_api.cpp`): **converte** o PKX para a geração do save
   (`save->transfer()` — sem caminho de transferência, mostra `NO_TRANSFER_PATH` e
   **não injeta**), **recalcula o checksum** (`refreshChecksum()`) e **registra na
   Pokédex** (`save->dex()`). Para o time: `pkx_update_party_data()` +
   `party_inject_pkx()` (sem `sav_box_decrypt/encrypt`).
5. Ao fim do script, o `ScriptScreen` re-criptografa as caixas
   (`TitleLoader::save->cryptBoxData(false)`) e **o usuário ainda precisa salvar pelo
   botão de save do PKSM** — as edições ficam só em memória até lá.
6. Compatibilidade: `sav_check_value(SAV_VALUE_SPECIES/MOVE/ITEM/ABILITY/BALL, valor)`
   consulta `save->availableSpecies()/availableMoves()/...` — é o mecanismo oficial
   da regra "vitrine".

### 2.2 Por que o clone-only sobre o PKSM-Core é mais seguro que editar à mão

| Superfície de erro | PKSM original (scripts ou UI de edição) | Clone-only sobre PKSM-Core |
|---|---|---|
| Quem define os campos do Pokémon | O usuário (ou o autor do script), campo a campo, podendo combinar valores impossíveis (ex.: habilidade que a espécie não tem, EV total > 510, golpe que a espécie não aprende) | Só builds **pré-validadas** na lista; o usuário só escolhe *qual* build e *onde* clonar |
| OT/TID/SID | Padrão do `config.json` do PKSM (`pkx_generate`), a menos que o script sobrescreva com `cfg_default_*` / `SAV_TID` | **Herdados do próprio save** (`sav->TID()/SID()/otName()/...`), como no V2 — o clone nasce como se fosse do treinador do save |
| Conversão de geração | `sav_inject_pkx` converte via `transfer()` — com perda silenciosa de campos (§0.1) | Não há conversão: o PKX nasce na geração do save (§1.2) |
| Momento da gravação | O usuário precisa lembrar de salvar no botão do PKSM; sair sem salvar perde tudo (ou, pior, o usuário acha que salvou e não salvou) | O app grava o arquivo e verifica por releitura no mesmo fluxo (§3.3) |
| Checagem de compatibilidade | Opcional no script (`sav_check_value` só existe se o autor chamar) | Obrigatória no fluxo (§3.2): sem passar no gate, nada é escrito |
| Criptografia das caixas | O script tem que parear `sav_box_decrypt/encrypt` — inverter ou esquecer "produz resultados imprevisíveis" (wiki) | Não existe essa etapa: `Sav::pkm()` criptografa cada Pokémon ao escrever (§1.4) |
| Erro humano de digitação | Teclado do 3DS, menus, `gui_numpad` — qualquer valor errado entra no save | Não há entrada de dados: as únicas escolhas são lista/destino/slot, todas com confirmação dupla |
| Tamanho do código que toca no save | App inteiro do PKSM (edição, storage, Wonder Cards, scripts picoC interpretados) | Um shim fino + um fluxo único de clone; o resto do app é UI de lista |

Em resumo: o clone-only reduz a superfície de erro a **três decisões do usuário**
(qual build, time ou caixa, qual slot) e **um caminho de código** (construir →
validar → injetar → re-assinar → verificar → gravar). Tudo o mais — offsets,
checksums, criptografia, conversão de formatos, contagens de time/caixa — é
responsabilidade do core, que é o mesmo código usado pelo PKSM há anos.

---

## 3. As GARANTIAS do homebrew

Checklist normativo. Cada item tem que existir no código do app; "garantia" aqui
significa comportamento implementado e testado (§5), não intenção.

### 3.1 Backup `.bak` antes de qualquer escrita

- **Quando:** antes de *qualquer* operação que escreva no arquivo do save — clonar
  (time ou caixa) é a única operação de escrita do app, mas a regra vale para o
  futuro (qualquer nova operação herda o mesmo fluxo).
- **Onde:** **fora** da pasta do Checkpoint. O `.bak` vai para
  `sdmc:/3ds/PokemonClone/backups/<identificador-do-jogo>/<slot-de-backup>/main.bak`
  (ou `.../main` + timestamp), **nunca** ao lado do `main` que o Checkpoint lê —
  ver §0.3 (a pasta de import do Checkpoint só pode conter o `main`).
- **Como:** cópia byte a byte do arquivo original, com verificação de tamanho
  (bytes copiados == tamanho do original) e, se possível, comparação de checksum
  simples do arquivo copiado. Se o backup falhar, **a operação é abortada antes de
  qualquer edição** (mensagem "Falha no backup. Não clonei." — mesmo padrão do V2,
  `doClone()` em `source/main.c`).
- **Retenção:** manter pelo menos o `.bak` da última operação por jogo, e nunca
  sobrescrever um `.bak` com um save que ainda não foi verificado (§3.3). Ideal:
  guardar também o backup do Checkpoint (o slot de backup original do usuário) —
  o `.bak` do app é a segunda camada, o backup do Checkpoint é a primeira (§5).
- **Restore pelo app:** botão/tecla (Y, como no V2) que copia o `.bak` de volta por
  cima do `main` e recarrega. O restore também deve ser verificado por releitura
  (espécie/nível do time ou `checksumsValid()`).

### 3.2 Validação do save antes de clonar

Ordem de checagem na abertura do save (todas antes de mostrar a lista de builds
como "clonável"):

1. **Arquivo legível e tamanho conhecido:** `Sav::getSave()` != `nullptr`. Se for
   `nullptr` → "Save não reconhecido." (No V2, erro `-5`; o Pokémon Cloner deve
   mostrar também o tamanho do arquivo, para diagnóstico.)
2. **Geração suportada:** `sav->generation()` ∈ {ONE, TWO, FOUR, FIVE, SIX, SEVEN}.
   Gen 3 (GBA) e LGPE/Gen 8/9 são reconhecidas pelo core mas **não** são escopo
   deste homebrew → recusar com "Geração não suportada por este app." (O core
   aceitaria; o app é que limita.)
3. **Checksums válidos na abertura:** `sav->checksumsValid() == true`. Se falso →
   recusar o clone e orientar: "Save com checksums inválidos. Restaure o backup no
   Checkpoint e tente de novo." (Mais duro que o V2, que só avisa — ver §1.6.)
4. **Jogo identificado:** `sav->version()` conhecido (ex.: X/Y/ORAS/SM/USUM,
   D/P/Pt/HG/SS, B/W/B2/W2, R/B/Y, G/S/C). O nome da pasta do Checkpoint é só rótulo.
5. **Destino válido:** time → slot 0–5 (e, se ocupado, confirmação dupla de
   substituição, §3.4); caixa → varrer `maxBoxes()` × slots procurando
   `pkm(caixa, slot)->species() == None`. Em Gen 1/2, respeitar `maxPkmInBox`
   (20 INT / 30 JPN) e `maxBoxes()` (12/8 Gen 1, 14/9 Gen 2) — o setter falha em
   silêncio fora disso (§0.5).
6. **Arquivos Personal presentes:** o app verifica na inicialização se
   `romfs:/personal/personal1, personal2, personal4, personal5, personal6, personal7`
   existem (e aborta o clone da geração correspondente com mensagem clara se faltar
   — ver §4.9). Não esperar o `std::runtime_error` estourar no meio do clone.

### 3.3 Verificação pós-escrita (com restore automático)

O fluxo do V2 (`doClone()` em `source/main.c` + `finishAndVerify()` em
`source/pksmcore_wrap.cpp`) é o mínimo; o Pokémon Cloner estende para todas as
gerações:

1. **Dentro do shim, antes de gravar:** `finishEditing()` + `checksumsValid()`.
   Se falhar → erro, **não gravar o arquivo**, restaurar o `.bak` (que neste ponto
   ainda é idêntico ao original, pois nada foi escrito).
2. **Gravar o arquivo** (temp + rename, §4.8) e checar o tamanho gravado.
3. **Reler do disco** (reabrir com `Sav::getSave()` do zero, não reutilizar o buffer
   em memória) e verificar:
   - `checksumsValid() == true` no arquivo relido;
   - o Pokémon clonado existe no destino: `pkm(slot)` / `pkm(caixa, slot)` com
     `species() == espécie da build`, `level() == nível da build` e
     `shiny() == shiny da build` (o V2 verifica os três desde a revisão M3);
   - em Gen 1/2, verificar também os DVs (`iv()` 0–15) quando a build definir shiny
     (os DVs são reescritos pela regra de shiny, §1.3.2);
   - em Gen 2, verificar `level()` **depois** de aplicar a nature (a EXP pode ter
     mudado o nível, §1.3.2).
4. **Se qualquer verificação falhar:** copiar o `.bak` por cima do `main`, reler de
   novo e mostrar "Verificação falhou. Backup restaurado." Se o restore do `.bak`
   também falhar: "Falhou e NÃO restaurei o .bak!" (mensagem distinta, como no V2) e
   orientar o restore manual no Checkpoint (§5).
5. **Só mostrar "OK! Pokémon clonado!" depois do passo 3.** Nunca comemorar antes
   de reler.

### 3.4 Regras de destino (time/caixa) e de substituição

- **Time:** o usuário escolhe o slot (0–5) e vê quem está nele antes de confirmar.
  Slot ocupado → **confirmação dupla explícita de substituição** ("Slot OCUPADO! A
  de novo p/ SUBSTITUIR o Pokémon!" — padrão do V2). O Pokémon substituído é perdido
  (não há "desfazer" além do `.bak` inteiro) — a UI tem que deixar isso claro.
- **Caixa:** sempre o **primeiro slot livre** (varredura `maxBoxes()` × 30, ou
  `maxPkmInBox` em Gen 1/2). Se não houver slot livre → "Caixa cheia! Libere um
  espaço." e nada é escrito. O usuário nunca escolhe um slot de caixa ocupado
  (não há substituição em caixa).
- **Contagem do time:** ao clonar para um slot além da contagem atual, ajustar
  `partyCount(slot+1)` (Gen 4–7; em Gen 1/2 o setter já faz isso sozinho, §1.4).
  Nunca deixar `partyCount` menor que o número de Pokémon presentes — `fixParty()`
  em Gen 1/2 e a leitura do jogo em Gen 4–7 contam os slots não vazios, e uma
  contagem errada esconde Pokémon do time ou mostra slots vazios como ocupados.
- **Nunca clonar para o slot 0 do time se o time estiver vazio e o jogo exigir
  inicial?** Não há essa exigência no core — `partyCount` é ajustado. Sem restrição
  extra.

### 3.5 Recusa de builds vitrine — sem escrever nada

- **Gate único, antes de qualquer escrita:** para a build escolhida e o save
  carregado, verificar com as funções do core:
  - `sav->availableSpecies().count(espécie) > 0`;
  - `sav->availableMoves().count(golpe) > 0` para os 4 golpes (e relearn moves, se
    usados — `invalidTransferReason()` checa os dois);
  - `sav->formCount(espécie) > forma` (com as exceções de Scatterbug/Spewpa e
    Mothim documentadas em `invalidTransferReason()`);
  - `sav->availableAbilities().count(habilidade) > 0` (só se geração > 2);
  - item: em Gen 1/2, converter para o ID da geração e checar nas listas
    `validItems1()`/`validItems2()`; em Gen 4+, `availableItems().count(item) > 0`;
  - Ball: `availableBalls()` (Gen 1/2 sempre Poké Ball — qualquer outra Ball é vitrine).
  - Alternativa equivalente: chamar `sav->invalidTransferReason(pk)` sobre o PKX
    já construído e mapear o retorno (`MOVE`/`SPECIES`/`FORM`/`ABILITY`/`ITEM`/`BALL`)
    para a mensagem. **Recomendado fazer os dois**: o gate por conjuntos (barato,
    antes de construir) e o `invalidTransferReason()` (definitivo, depois de construir).
- **Comportamento na recusa:** mensagem clara com o motivo exato
  ("Este Pokémon não existe em Pokémon Yellow — só de vitrine. Nada foi alterado."),
  a build continua **listada** (com a marca de vitrine) para consulta, e **nenhum
  byte do save é tocado**: sem `.bak` criado, sem `finishEditing()`, sem gravação.
  A recusa tem que ser distinguível de erro: não é falha, é decisão.
- **Regras por grupo (decisão do usuário, 2026-12-04 18:57):** a mesma lógica vale
  para itens, natures, formas e habilidades — tudo que for de jogo posterior e não
  existir no jogo carregado fica só de vitrine. Em Gen 1/2 isso inclui *todas* as
  natures e habilidades (não existem nessas gerações) e todos os itens de Gen 3+.

---

## 4. Condições que poderiam corromper um save — e como cada uma é prevenida

Legenda: **P** = prevenido pelo core · **A** = prevenido pelo app (shim/UI) ·
**T** = detectado pelo teste/verificação (§3.3, §5).

### 4.1 Offsets errados (escrever no lugar errado do save)

- **Risco:** escrever bytes de Pokémon num offset que pertence a outro bloco
  (dinheiro, Pokédex, Wonder Cards) corrompe dados alheios ao clone.
- **Prevenção (P):** o app nunca calcula offsets. Todos os offsets vivem nas classes
  `Sav*` (`boxOffset()`/`partyOffset()` por geração, ex.: `SavXY` define
  `Box = 0x22600`, `Party = 0x14200`; `SavUSUM` define `Box = 0x5200`,
  `Party = 0x1600`). O shim só chama `sav->pkm(...)` com índices lógicos
  (caixa/slot). Nenhum `memcpy` para offset fixo pode existir no código do app —
  revisar isso em code review.
- **Prevenção (A):** o shim valida os índices antes de chamar o core
  (`box < maxBoxes()`, `slot < 30` ou `< maxPkmInBox` em Gen 1/2, `slot < 6` no time).
  Em Gen 1/2 o setter ignora escrita fora do limite **em silêncio** (§0.5) — a
  validação do app é a única barreira, e a verificação pós-escrita (§3.3) é o
  detector.
- **Diferenças por geração:** Gen 4/5 têm **dois blocos** (General/Storage) e duas
  cópias do save; os offsets de `SavDP`/`SavBW` são relativos a `gbo`/`sbo`
  (cópia ativa). O app não precisa saber disso — mas precisa saber que **não deve
  somar `0x40000` a nada** nem tentar "corrigir" a cópia de reserva.

### 4.2 Checksum não recalculado

- **Risco:** o jogo (todas as gerações) verifica checksums ao carregar; um save com
  conteúdo alterado e checksum antigo é recusado como corrompido — ou, em Gen 4/5,
  o jogo carrega a cópia de reserva e o usuário "perde" o save atual.
- **Prevenção (P):** `finishEditing()` recalcula tudo (§1.5): Gen 1 `diff8`, Gen 2
  `bytewiseSum16`, Gen 4 2× CCITT-16, Gen 5 70× CCITT-16, Gen 6 55× CCITT-16,
  Gen 7 39× CRC-16 + SHA-256 + memecrypto. O app **sempre** chama `finishEditing()`
  após `pkm()` e **sempre** confere `checksumsValid()` antes de gravar.
- **Prevenção (A/T):** se `checksumsValid()` falhar após `finishEditing()`, o shim
  retorna erro e o app restaura o `.bak` sem gravar. A releitura pós-gravação
  confere os checksums no arquivo em disco (§3.3).
- **Armadilha Gen 7:** o `resign()` de Gen 7 limpa a região de assinatura dentro dos
  blocos antes de calcular o CRC (`SavUSUM::resign()`); `checksumsValid()` faz a
  mesma limpeza ao conferir. Se o app (ou um futuro código) recalcular CRCs "por
  fora" sem essa limpeza, os valores divergem. **Nunca recalcular checksums fora do
  core.**

### 4.3 Espécie/forma inexistente no jogo

- **Risco:** espécie > limite do formato (ex.: #722 em Gen 6, #152 em Gen 1) ou forma
  sem suporte (ex.: forma Alola em Gen 6, forma Hisui em Gen 7) produz um Pokémon
  que o jogo não reconhece — vira Bad Egg, some da caixa ou trava a Pokédex.
- **Prevenção (A):** gate de vitrine (§3.5): `availableSpecies()` + `formCount()`.
  O shim também valida `espécie != 0 && espécie <= limite do formato`
  (`FORMAT_SPECIES_LIMIT`: Mew 151, Celebi 251, Arceus 493, Genesect 649, 721, 807)
  antes de construir o PKX — o V2 já faz isso para Gen 6/7 (`species > 721` → erro).
- **Prevenção (P):** `Sav::dex()` ignora espécies indisponíveis; `PKX::getPKM()`
  retorna `nullptr` para comprimento inválido; os setters de espécie do core não
  validam o limite — por isso a validação tem que ser do app, não do core.

### 4.4 Golpes/habilidades inválidos para a geração

- **Risco:** golpe que não existe na geração (ex.: golpe Gen 8 em Gen 7, golpe
  Gen 2 em Gen 1), habilidade de slot inexistente (oculta em Gen 4), habilidade que
  a espécie não tem naquele jogo (ex.: Gengar Levitate Gen 6 vs Cursed Body Gen 7).
- **Prevenção (A):** gate por `availableMoves()` / `availableAbilities()` (§3.5) e
  pela tabela Personal da geração (`setAbility(slot)` resolve a habilidade da
  espécie/forma **naquele jogo** — o ID da lista nunca é escrito diretamente).
  Golpes: checar os 4 + PP (`healPP()` usa a tabela do core; um golpe inválido
  devolve PP 0 — o shim deve recusar golpe com `maxPP == 0`).
- **Prevenção (T):** a verificação pós-clone lê os 4 golpes de volta e compara com
  a build.
- **Gen 1/2:** golpes limitados ao máximo da geração (`move > save.maxMove()` →
  `Move::None` na conversão do core — no nosso construtor nativo, é recusa/vitrine,
  nunca silenciar para `None` sem avisar, porque "golpe sumiu" é pior que "não clonou").

### 4.5 Party/box cheio

- **Risco:** escrever além do fim do time (slot 6+) ou da caixa (slot 30+, caixa
  inexistente) sobrescreve o bloco seguinte no save.
- **Prevenção (P):** os setters do core checam a geração, mas **não** checam todos
  os limites (Gen 1/2: silêncio; Gen 4–7: `pkm()` ignora PKX de geração errada, mas
  aceita qualquer índice dentro do `u8` — `boxOffset()` calcula o offset
  aritmeticamente, sem checar `box < maxBoxes()`).
- **Prevenção (A):** validar `slot < 6` (time), `caixa < maxBoxes()` e
  `slot < 30` (ou `< maxPkmInBox` em Gen 1/2) **no shim, antes de chamar o core**;
  procurar o primeiro slot livre varrendo o save (nunca assumir que "a caixa 1 tem
  espaço"); se não houver slot livre, recusar com "Caixa cheia!".
- **Contagem do time:** ajustar `partyCount()` (Gen 4–7) ou deixar o setter Gen 1/2
  ajustar; nunca clonar para o time sem atualizar a contagem (§3.4).

### 4.6 Save de jogo/região diferente

- **Risco:** abrir um save de outro jogo (ex.: `main` de Ultra Sun num fluxo que
  esperava Sun) e injetar um PKX do formato errado; ou abrir um save japonês como
  internacional (Gen 1/2: caixas de 20 vs 30, nomes de 11 vs 6 caracteres).
- **Prevenção (P):** `Sav::getSave()` distingue os jogos pelo tamanho e por
  marcadores internos (Gen 4/5: identificadores de bloco; Gen 1/2: estrutura das
  listas + marcadores de versão/idioma; Gen 6/7: tamanho exato do `main`).
  Dois jogos nunca compartilham o mesmo `Sav` — cada tamanho vira uma classe.
- **Prevenção (A):** usar `sav->generation()`/`sav->version()` como fonte da verdade
  (§1.1), nunca o nome da pasta; herdar OT/TID/SID/idioma/país do save (§1.3.1);
  em Gen 1/2, usar o flag japonês do `Sav` para o comprimento do PKX (§1.3.2).
- **Região:** o core lê idioma/região do próprio save; como o clone herda tudo do
  save, não existe "build de outra região" — a build é neutra até ser instanciada
  no save. O único campo sensível a região é o nome do OT/apelido (charset JPN vs
  INT), tratado em §1.3.2.

### 4.7 Escrita interrompida (energia, SD removido, HOME no meio da gravação)

- **Risco:** o arquivo `main` fica truncado ou pela metade; na próxima abertura o
  jogo (ou o core) não reconhece o save.
- **Prevenção (A):** gravar em **arquivo temporário** (`main.tmp` na mesma pasta do
  Checkpoint, ou na pasta do app) e **renomear** para `main` só depois de fechar o
  arquivo com sucesso e conferir o tamanho. No FAT do 3DS o rename é a operação
  mais próxima de atômica que existe; o `.bak` (em pasta separada, §3.1) sobrevive
  a qualquer interrupção, porque ele foi escrito **antes** da edição começar.
- **Prevenção (T):** após gravar, reler e verificar (§3.3). Se o arquivo estiver
  truncado, `getSave()` retorna `nullptr` ou `checksumsValid()` falha → restore
  do `.bak`.
- **Limite do app:** a escrita no **cartucho de DS** é feita pelo Checkpoint (restore),
  não pelo Pokémon Cloner. O Checkpoint 5.3.0 lê de volta cada página que escreve no
  cartucho para verificar. A responsabilidade do Pokémon Cloner termina no arquivo
  `main` verificado no SD.

### 4.8 Erro de gravação em disco (fwrite curto, SD cheio, SD com defeito)

- **Risco:** `fwrite()` escreve menos bytes que o pedido (o V2 checa isso em
  `savefile_write()` e retorna erro) ou o SD está cheio.
- **Prevenção (A):** checar o retorno de **cada** `fwrite`/`fclose` (o V2 já faz;
  manter), checar o tamanho do arquivo após gravar, e tratar qualquer divergência
  como falha total → restore do `.bak` (§3.3 passo 4). Nunca considerar "gravou
  parcialmente" como sucesso.
- **Prevenção (T):** a releitura pós-gravação detecta arquivo curto ou corrompido.

### 4.9 Dados Personal ausentes (`personal1`…`personal9a`)

- **Risco:** sem a tabela Personal da geração, `setAbility()`, `level()` (EXP),
  `baseFriendship()` e os construtores de `Personal*` falham com
  `std::runtime_error("Could not open personal file...")`. O shim captura a exceção
  e devolve erro — o clone falha, mas o save não corrompe (nada foi escrito ainda se
  a falha ocorrer na construção; se ocorrer depois de `pkm()` mas antes de
  `finishEditing()`, o buffer em memória está sujo mas o arquivo em disco está
  intacto e o `.bak` é restaurado).
- **Prevenção (A):** verificar a existência dos 6 arquivos necessários
  (`personal1, personal2, personal4, personal5, personal6, personal7`) na
  inicialização do app e avisar qual geração está indisponível; embarcar os 12
  arquivos no RomFS como o V2 (`romfs:/personal/`, copiados do submódulo `core/`
  pelo workflow antes do `make` — ver `include/PKSMCORE_CONFIG.h` do V2 e
  `tools/populate-romfs.sh`).
- **Prevenção (P):** o core só lança a exceção quando a tabela é **usada** (lazy);
  o app deve forçar o uso cedo (ex.: construir um PKX descartável de cada geração
  na inicialização, ou só checar a existência do arquivo) para falhar antes de o
  usuário escolher a build, não no meio do clone.

### 4.10 Pokémon em texto claro na caixa (Bad Egg)

- **Risco:** slots de caixa são armazenados **criptografados** (Gen 4–7). Escrever
  um PKX descriptografado ali faz o jogo ler um Bad Egg.
- **Prevenção (P):** `Sav::pkm(box, slot)` sempre criptografa (`encrypt()`) antes de
  copiar (§1.4). O app nunca escreve bytes de PKX diretamente no buffer do save.
- **Gen 1/2:** não há criptografia (`encrypt()` vazio) — não há esse risco.

### 4.11 `partyClone()` / `updatePartyData()` esquecidos

- **Risco:** clonar um PKX de caixa direto no time (sem expandir para o formato de
  time e sem recalcular os stats de batalha) deixa o time com HP/stats zerados ou
  com o tamanho errado — o jogo pode travar ao abrir o time ou mostrar o Pokémon
  com 0 HP.
- **Prevenção (P):** `Sav::pkm(slot)` (Gen 4–7) chama `partyClone()` internamente,
  que expande para `PARTY_LENGTH` e chama `updatePartyData()` (`source/pkx/PKX.cpp`).
  Em Gen 1/2, `partyClone()` ≡ `clone()` e o setter escreve os bytes de time + os
  arrays de nomes; `updatePartyData()` existe e é chamado pelo core na leitura de
  caixa (`Sav1::pkm(box, slot)` chama `updatePartyData()` no PKX lido).
- **Prevenção (A):** o shim do Pokémon Cloner deve usar **sempre** `sav->pkm(pk, slot)`
  para o time — nunca copiar `rawData()` de um PKX de caixa para o offset do time.

### 4.12 Pokédex não registrada (não é corrupção, é incompletude)

- **Risco:** o clone existe mas não conta como capturado; em Gen 6/7 isso afeta
  DexNav/contagem; em Gen 1/2, visto/capturado.
- **Prevenção (A):** chamar `sav->dex(pk)` após injetar (§0.6). `dex()` é seguro:
  ignora espécies indisponíveis e ovos, e só liga flags (nunca desliga).

### 4.13 Concorrência: o jogo (ou o Checkpoint) com o save aberto

- **Risco:** editar o arquivo enquanto outro processo o usa.
- **Prevenção (A):** o homebrew roda no Homebrew Launcher com o jogo **fechado**
  (o 3DS não roda dois títulos ao mesmo tempo). O fluxo é sempre:
  Checkpoint (backup) → fechar o Checkpoint → Pokémon Cloner (edita o `main` do
  backup) → Checkpoint (restore). O app deve recusar-se a operar se o arquivo
  `main` estiver sendo usado por outro processo (na prática, se o `fopen` falhar) e
  nunca tocar em `extdata`/save vivo do jogo — só nos backups do Checkpoint.

### 4.14 Build com dados fora do intervalo (nível 0/101, IV 32, EV total > 510)

- **Risco:** valores fora do intervalo produzem PKX inválido (nível 0 = Bad Egg;
  EV total > 510 é aceito pelo core — ele não valida — mas o jogo pode recalcular
  ou o PKHeX sinalizar como ilegal; IV 32 estoura o campo de 5 bits).
- **Prevenção (A):** validar a build **na carga da lista** (não no momento do clone):
  nível 1–100, nature 0–24, ability_slot 0–2, IVs 0–31 (0–15 em Gen 1/2, com o
  mapeamento documentado), EVs 0–252 por stat e total ≤ 510 (Gen 4+), gênero 0–2,
  forma < `formCount()`, golpes != 0. O V2 já valida parte disso no shim
  (`species 1–721, level 1–100, nature ≤ 24, ability_slot ≤ 2, gender ≤ 2`, data
  válida). O Pokémon Cloner estende a validação para Gen 1/2/4/5 e para os EVs.
- **Prevenção (T):** a verificação pós-clone confere espécie/nível/shiny; uma
  validação de IVs/EVs por releitura pode ser acrescentada (ler o PKX clonado e
  comparar os 6 IVs/EVs com a build).

---

## 5. Protocolo de teste seguro

### 5.1 Preparação (sempre, antes do primeiro clone num save real)

1. **Backup no Checkpoint primeiro.** Abrir o Checkpoint, selecionar o jogo,
   fazer backup num slot. Esse é o backup nº 1 (o "estado bom conhecido").
   **Não pular este passo nunca** — o `.bak` do app é a camada 2, não a 1.
2. **Copiar o backup para o PC** (via FTP do Checkpoint, ou tirando o SD), se o
   save tiver valor. Um backup que só existe no mesmo SD não protege contra SD
   com defeito.
3. **Save descartável para o primeiro teste de cada geração.** Criar um save novo
   (novo jogo, ou um save de teste) e usá-lo para o primeiro clone daquela geração.
   Só clonar no save principal depois que o descartável passar no teste completo
   (§5.2) **naquela geração e naquele jogo**.
4. **Anotar antes:** jogo, versão, tamanho do arquivo `main`, `checksumsValid()` na
   abertura (o app pode mostrar), e o conteúdo do time/caixa de destino.

### 5.2 Teste do clone (por geração e por jogo)

Para cada geração (Gen 1, Gen 2, Gen 4, Gen 5, Gen 6, Gen 7) e para cada jogo que o
usuário for usar, executar nesta ordem, no save descartável:

1. Abrir o save no Pokémon Cloner; confirmar que o jogo foi reconhecido
   (nome/versão certos) e que os checksums estavam válidos na abertura.
2. Clonar **uma** build simples (ex.: espécie comum, nível 50, sem shiny, sem item)
   para a **caixa** (primeiro slot livre). Confirmar a mensagem de OK.
3. Sair do app, abrir o Checkpoint, **restaurar** o save editado para o jogo.
4. Abrir o jogo: confirmar que o save carrega, que o Pokémon está na caixa, com
   espécie/nível/gênero certos, e que o jogo não mostra "save corrompido".
5. Repetir para o **time** (slot vazio e slot ocupado com confirmação dupla),
   para um build **shiny**, um build com **item**, um build com **forma** (ex.: Unown
   em Gen 2, Rotom em Gen 4, Alola em Gen 7) e um build **vitrine** (ex.: espécie de
   Gen 7 num save Gen 6 — tem que recusar sem alterar nada; conferir que o arquivo
   `main` não mudou: comparar o tamanho e, se possível, o hash com o backup).
6. Testar o **restore do `.bak` pelo app (Y)**: clonar, apertar Y, confirmar que o
   time/caixa voltou ao estado anterior.
7. Testar o **restore no Checkpoint**: restaurar o slot de backup original e
   confirmar que o jogo volta ao estado pré-clone.
8. Só então repetir no save principal — e mesmo assim, um build por vez nas
   primeiras vezes.

### 5.3 Se o jogo recusar o save ("save corrompido" / tela de erro / volta ao menu)

1. **Não salvar por cima.** Não abrir o jogo de novo e não deixar ele criar um save
   novo no lugar.
2. **Restaurar o `.bak` pelo app** (Y no Pokémon Cloner), se o `.bak` existir.
   Se o app não abrir ou o `.bak` não estiver lá:
3. **Restaurar no Checkpoint:** abrir o Checkpoint, selecionar o jogo e o slot de
   backup original, restaurar. (Lembrar: a pasta de import só pode conter o `main` —
   se houver um `main.bak` ou `main.tmp` na pasta, remover antes de restaurar.)
4. Abrir o jogo e confirmar que o save original voltou.
5. **Se nem o Checkpoint restaurar:** copiar o backup do PC de volta para o SD
   (`sdmc:/3ds/Checkpoint/saves/.../main`) e restaurar de novo. Se não houver backup
   no PC, o `.bak` do app (em `sdmc:/3ds/PokemonClone/backups/...`) é o último recurso
   — copiar para a pasta do Checkpoint como `main` e restaurar.
6. **Reportar:** anotar jogo, geração, build, destino e a mensagem de erro do app;
   não tentar "clonar de novo do mesmo jeito" — o próximo passo é investigar (§7),
   não repetir.

### 5.4 O que NUNCA fazer durante o teste

- Nunca testar o primeiro clone de uma geração no save principal.
- Nunca clonar com o jogo aberto (o 3DS não permite, mas não tentar contornar).
- Nunca apagar o backup do Checkpoint antes de confirmar que o clone funcionou.
- Nunca colocar o `.bak` dentro da pasta do Checkpoint (§0.3).
- Nunca editar o `main` com outro editor (PKHeX, hex) entre o clone e o teste —
  isso invalida o teste.

---

## 6. Riscos residuais (depois de todas as prevenções)

| # | Risco residual | Por que persiste | Mitigação |
|---|---|---|---|
| R1 | Bug desconhecido no PKSM-Core numa geração pouco testada (Gen 1/2 JPN/KOR, Gen 4 HGSS) | O core é muito usado em Gen 6/7, menos em Gen 1/2/4/5; os caminhos JPN/KOR têm menos usuários | Teste por jogo/geração (§5.2); começar por builds simples; reportar e fixar antes de ampliar |
| R2 | `checksumsValid()` não cobre tudo (Gen 1: somas das caixas; Gen 7: assinatura memecrypto) | Limitação do próprio core (§1.6) | Verificação por releitura (§3.3) + teste no jogo real (§5.2) |
| R3 | Falha de hardware (SD com defeito, queda de energia no meio do rename) | Fora do alcance do software | Backup no PC (§5.1 passo 2); `.bak` em pasta separada; temp + rename |
| R4 | Build "legal" no core mas ilegal no jogo (ex.: golpe que a espécie não aprende, combinação impossível de obter legitimamente) | O core não valida legality (só existência); o jogo aceita, mas o Pokémon pode ser sinalizado em torneios/online | As listas são curadas (só builds possíveis); não é risco de corrupção, é de legality — documentar nas listas |
| R5 | Conversão de item nacional → Gen 1/2 errada (item sem equivalente) | `ItemConverter` existe no core, mas o mapeamento precisa ser validado por item | Gate por `validItems1()/validItems2()`; item sem equivalente → vitrine |
| R6 | Nature impossível em Gen 2 naquele nível (§1.3.2) | Acoplamento EXP/nature | Fórmula de EXP + verificação de nível; se impossível, vitrine ou nature "a que sair" avisada |
| R7 | Habilidade oculta em Gen 4 | `setAbility(2)` em Gen 4 não verificado | Regra segura: slot 2 = vitrine em Gen 4 até confirmar (§7) |
| R8 | O usuário restaura o save errado no Checkpoint (slot errado) e acha que o clone "sumiu" ou "corrompeu" | Erro operacional, não do app | UI mostra jogo/slot de destino; protocolo de teste anota tudo (§5.1 passo 4) |
| R9 | Checkpoint desatualizado sem suporte a DS/VC no console do usuário | Versões antigas do Checkpoint não listam DS/VC | Exigir Checkpoint 3.8+ (DS) / versão com VC; documentar na README; o app pode detectar a ausência do arquivo e orientar |

---

## 7. Itens A CONFIRMAR (não usar como fato na implementação)

1. `PK1::nature()` / `PK1::shiny()` — ler `source/pkx/PK1.cpp`: a nature é derivada
   da EXP como em Gen 2? O shiny segue a mesma regra de DVs? (O jogo não usa nenhum
   dos dois em Gen 1; só importa para transferência futura e para a UI não prometer
   o que não existe.)
2. `PersonalDPPtHGSS::ability(espécie, 2)` / `PK4::setAbility(2)` — o que acontece
   com habilidade oculta em Gen 4? (Ver §4.4 / R7.)
3. Nome e layout exatos dos arquivos que o Checkpoint produz para VC (Gen 1/2) e
   para cartucho de DS (Gen 4/5) no console do usuário: o arquivo se chama `main`?
   Há outros arquivos na pasta? (Afeta a varredura de saves do app e a regra do
   §0.3.) Confirmar no 3DS antes de fechar a UI de seleção de save.
4. Tamanho exato do save VC (32 KiB — `SaveSize::GB_INT`/`GB_JPN`) e se o Checkpoint
   entrega o save "pelado" ou com embrulho (o core tolera embrulho via
   `recognizeSaveLayout()`, mas o app deve saber o que esperar).
5. Comportamento do `Sav::getSave()` com save Gen 4/5 cuja cópia ativa é a segunda
   (`gbo/sbo = 0x40000`): confirmado pelo código (`GBO()`/`SBO()` comparam os
   contadores das duas cópias), mas vale um teste real com um save DS que já tenha
   as duas cópias divergentes.
6. `PK2::metLevel()` com nível > 63 (truncamento `& 0x3F`): confirmado no código;
   falta decidir o comportamento da UI (mostrar "Nv. encontro: 36" ou omitir o campo
   em Gen 2).
7. Mapeamento IV → DV (Gen 1/2) e EV → stat exp (Gen 1/2) das listas: decidir os
   valores e documentar nas listas (ver §1.3.2). Não deixar o core truncar sem aviso.
8. Versão mínima do Checkpoint com suporte a DS e a VC no console do usuário
   (ver R9) e se o Checkpoint `.3dsx` (Rosalina) basta para DS ou se é preciso o
   `.cia` (para WarioWare D.I.Y. o `.cia` é obrigatório; para os jogos Pokémon de DS,
   confirmar).

---

## 8. Fontes

**PKSM-Core — commit `05f1be33c86d98ab379b7f0ae3db455e7782e50f`
(FlagBrew/PKSM-Core), lido via arquivos raw no GitHub em 2026-12-04:**

- `include/sav/Sav.hpp` — `Sav` base: `getSave()`, `finishEditing()`/`beginEditing()`,
  `checksumsValid()` (padrão `true`), `transfer()`, `invalidTransferReason()`,
  `availableSpecies/Moves/Items/Abilities/Balls()`, `formCount()`, `maxBoxes()`,
  `pkm()` (time/caixa), `dex()`, `cryptBoxData()`, `fixParty()`.
- `source/sav/Sav.cpp` — `getSave()`/`buildSave()` (tamanhos → classes),
  `checkGBType()`/`checkDSType()`/`isValidDSSave()`, `transfer()` (switch por geração),
  `invalidTransferReason()` (MOVE/SPECIES/FORM/ABILITY/ITEM/BALL),
  `displayTID()`/`displaySID()`.
- `include/pkx/PKX.hpp` — `getPKM()`, `partyClone()`, `getRandomPID()`, setters da base.
- `source/pkx/PKX.cpp` — `partyClone()` (expande caixa → time + `updatePartyData()`),
  `expTable()` (EXP por nível/taxa).
- `include/pkx/PK1.hpp` / `source/pkx/PK1.cpp` (parcial) — `BOX_LENGTH 33`,
  `PARTY_LENGTH 44`, `JP/INT_LENGTH_WITH_NAMES 59/69`, limite Mew, `maxIV 0xF`,
  `maxEV 0xFFFF`, sem habilidade/PID/SID/Ball/met, `PersonalRGBY`.
- `include/pkx/PK2.hpp` / `source/pkx/PK2.cpp` — `BOX_LENGTH 32`, `PARTY_LENGTH 48`,
  `JP/INT_LENGTH_WITH_NAMES 63/73`, limite Celebi, `maxIV 0xF`, `PersonalGSC`,
  `nature() = EXP % 25`, `shiny()` = regra dos DVs (DEF/SPD/SPATK 10, ATK bit 1),
  `convertToG1()` (item → `catchRate`, golpes > máx → `None`),
  `convertToG7()` (PID/EC aleatórios, 3 IVs perfeitos sorteados, habilidade oculta
  padrão, Dizzy Punch removido, `metLocation 0x7541`).
- `include/pkx/PK4.hpp` — `BOX_LENGTH 136`, `PARTY_LENGTH 236`, limite Arceus,
  `maxIV 31`, `maxEV 252`, total 510, `PersonalDPPtHGSS`, `banned[8]` (HMs),
  `refreshChecksum()`.
- `include/pkx/PK5.hpp` — `BOX_LENGTH 136`, `PARTY_LENGTH 220`, limite Genesect,
  `PersonalBWB2W2`, `refreshChecksum()`.
- `source/sav/Sav1.cpp` / `include/sav/Sav1.hpp` — `finishEditing()` (fix + somas
  `diff8`), `checksumsValid()` (só soma principal), `maxBoxes()` JPN 8 / INT 12,
  `pkm()` time/caixa (extensão de contagem, falha silenciosa fora do limite),
  `fixBox()`/`fixParty()`, `dex()` (visto + capturado).
- `source/sav/Sav2.cpp` / `include/sav/Sav2.hpp` — `finishEditing()` (soma
  `bytewiseSum16` nas duas cópias), `checksumsValid()` (só primária),
  `maxBoxes()` JPN 9 / INT 14, `getVersion()` (INT/JPN/KOR).
- `source/sav/Sav4.cpp` / `include/sav/Sav4.hpp` — `GBO()`/`SBO()` (cópia ativa por
  contadores), `resign()` (2× CCITT-16), `checksumsValid()`, `maxBoxes() 18`,
  `pkm()` (partyClone + encrypt).
- `source/sav/SavBW.cpp` — `resign()` (70 blocos CCITT-16 em `chkofs` + `chkMirror`),
  `checksumsValid()` (70 blocos).
- `include/sav/Sav5.hpp` — `finishEditing() = resign()`, `maxBoxes() 24`.
- `source/sav/Sav6.cpp` / `include/sav/Sav6.hpp` — `finishEditing() = resign()`,
  `maxBoxes() 31`, `pkm()` (partyClone + encrypt; caixa criptografada, "plaintext
  becomes a Bad Egg"), `dex()` (owned/seen/display/idioma/formas).
- `source/sav/Sav7.cpp` / `include/sav/Sav7.hpp` — `finishEditing() = resign()`,
  `maxBoxes() 32`.
- `source/sav/SavXY.cpp` — `resign()` (55 blocos CCITT-16, `0x6541A`),
  `checksumsValid()`.
- `source/sav/SavUSUM.cpp` — `resign()` (39 blocos CRC-16 + SHA-256 da tabela
  `0x6CA00/0x150` + `memecrypto_sign` em `0x6C100`), `checksumsValid()` (CRC-16 com
  limpeza da região de assinatura).

**Arquivos locais (projeto, lidos em 2026-12-04):**

- `~/workspace/pokemon-save-editor-pksmcore/source/pksmcore_wrap.cpp` — shim C++:
  `pksmcore_open()` (`Sav::getSave`, erro -1), `finishAndVerify()`
  (`finishEditing()` + `checksumsValid()`), `pksmcore_clone_build()` (ordem dos
  setters, `setAbility(slot)`, `shiny()` após os campos, `level()` → EXP,
  `healPP()`, OT herdado, cast `PK6*`/`PK7*` p/ país/região, `partyCount()` ajustado,
  `pkm(*pk, slot)` / `pkm(*pk, box, slot, false)`; **sem** `dex()`).
- `~/workspace/pokemon-save-editor-pksmcore/source/pksmcore_wrap.h` — API do shim,
  assinaturas do core usadas, `PksmBuild`.
- `~/workspace/pokemon-save-editor-pksmcore/source/savefile.c` — `savefile_load()`
  (erro `-5` = save não reconhecido), `savefile_backup()`/`savefile_restore()`
  (`.bak` ao lado do `main`), `GAME_LIST` (title IDs e tamanhos Gen 6/7).
- `~/workspace/pokemon-save-editor-pksmcore/source/main.c` — `doClone()` (backup →
  clone → gravar → reler → verificar espécie/nível/shiny → restore do `.bak` em caso
  de falha), `doMoneyMax()`/`doLevel100()`/`doToggleShiny()` (mesmo padrão),
  exigência de `versionKnown` (title ID da pasta).
- `~/workspace/pokemon-save-editor-pksmcore/include/PKSMCORE_CONFIG.h` — pastas
  `romfs:/personal/` (12 arquivos `personal1`…`personal9a`, obrigatórios;
  `readPersonal()` lança `runtime_error` se faltar) e `romfs:/strings/`.
- `~/workspace/pokemon-save-editor-pksmfull/docs/api-scripts-pksm.md` — API picoC do
  PKSM original: `pkx_generate` → `pkx_set_value` → `sav_inject_pkx` /
  `party_inject_pkx`, `sav_box_decrypt/encrypt`, `sav_check_value()` (vitrine),
  `sav_inject_pkx` (transfer + `refreshChecksum` + `dex`), `ScriptScreen`
  (re-criptografa caixas; usuário precisa salvar no botão do PKSM).

**Web (Checkpoint):**

- GameBrew — "Checkpoint 3DS" (v5.3.0, 2026-10-14): backup/restore de 3DS, DS,
  DSiWare e GBA VC; v5.3.0 verifica cada página escrita no cartucho DS.
- Project Pokémon — "Managing 3DS Saves: Using Checkpoint": backup/restore de 3DS,
  GB/GBC VC e NDS; a pasta de import deve conter **somente o arquivo `main`**
  (sem `main.bak`).
- Brewology — "Checkpoint v5.3.0 for 3DS": save manager para 3DS, DS, DSiWare e GBA VC.

**Licença:** PKSM-Core é GPL-3.0 com Termos Adicionais 7.b e 7.c (ver cabeçalhos dos
arquivos). O Pokémon Cloner que o incorpora precisa manter a licença e os créditos
FlagBrew.
