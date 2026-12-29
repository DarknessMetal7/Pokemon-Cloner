# Pokémon Cloner — homebrew só de clonagem (PKSM-Core)

**Homebrew só de clonagem de Pokémon, por DarknessMetal7.**

> **Som da logo (2026-12-29):** a logo Team Darkness Metal entra com fade-in suave, zoom sutil centrado sem cortar, leve pulso de brilho e fade-out; junto dela toca o riff de guitarra metal oficial aprovado pelo Guigo, embutido em 22050 Hz e volume seguro; pular a logo corta o som, a BGM só começa depois e falha de áudio nunca impede o app de abrir. No teste em aparelho, confira efeito e som na logo, corte ao pular/HOME e BGM sem sobreposição.
Repositório: https://github.com/DarknessMetal7/Pokemon-Cloner

**Versão 1.1.0** (local, ainda não subida): abertura com a logo
**Team Darkness Metal** na tela de cima (tela de baixo preta, ~2,4 s,
qualquer botão/toque pula), antes da interface e da música. Se a
logo não carregar, o app abre normal.

**Teste da 1.1.0:** desinstale o `.cia` antigo e instale o novo
(nunca instale por cima). Confira a logo ao abrir, pular com
botão/toque, sair com **HOME** durante a logo e no menu, e sair com
**START**/menu (B 2× no menu) — tudo sem crash. Clone só em **save
descartável**, com backup do Checkpoint antes; nunca no save
principal.

O Pokémon Cloner lê o save do jogo (backup do Checkpoint, arquivo
`main`) e clona **variações prontas 3+3 por jogo** para o time ou
para a caixa: para cada Pokémon, em cada jogo em que ele aparece
legitimamente, são **3 variações competitivas + 3 de história**,
com golpes/habilidade/item legais naquele jogo (base de 46.728
variações, 16 grupos de jogos Gen 1–7, embutida em
`romfs/builds/builds.bin`, CRC `c05cf56a`). **Não há nenhuma função
de edição**: só escolher uma variação pronta e clonar.

Visual **Opção A estilo PKSM** (igual à Pokédex): grade de toque
6×5 com sprites embutidos na tela de baixo, selecionado grande na
tela de cima, página com os 6 cards. Dá para **navegar e ver os
Pokémon sem jogo/save carregado** (menu "Ver Pokémon" → escolher o
jogo); clonar só com save. Ao carregar o save, o contexto troca
para o jogo do save e tudo é revalidado antes de confirmar.

## Instalar

1. Instale o `.cia` pelo FBI (ou rode o `.3dsx` pelo Homebrew Launcher).
2. No 3DS, abra o **Checkpoint** e faça backup do jogo Pokémon.
3. Abra o Pokémon Cloner: veja os Pokémon sem save, ou escolha o
   save, a espécie na grade, 1 das 6 variações, time ou caixa e
   confirme **2 vezes**.
4. Volte ao Checkpoint e **restaure o save** para jogar com o clone.

## Jogos suportados

| Geração | Jogos | Onde o save vem |
|---|---|---|
| Gen 1/2 | Red, Blue, Yellow, Gold, Silver, Crystal | Virtual Console (Checkpoint) |
| Gen 3 | Ruby/Sapphire, Emerald, FireRed/LeafGreen | Só consulta (sem save) |
| Gen 4/5 | Diamond, Pearl, Platinum, HG/SS, Black/White, Black 2/White 2 | Cartucho de DS (Checkpoint) |
| Gen 6/7 | X/Y, ORAS, Sun/Moon, Ultra Sun/Ultra Moon | Cartucho de 3DS (Checkpoint) |

O app aceita qualquer `main` que o PKSM-Core reconheça e identifica o
jogo pelo próprio save — não pelo nome da pasta do Checkpoint. Se o
jogo do save não for reconhecido, o clone fica bloqueado (nunca
adivinhar a versão para injetar).

## Como usar (controles)

Mesmos botões da Pokédex (convenções do PKSM):

- **D-pad/Circle Pad**: mover na grade / trocar card. **A**: abrir
  página / confirmar (2× clona). **B**: voltar (no menu, 2× sai).
- **L/R**: rolar a grade de página / trocar o card na página.
- **X**: trocar forma (na página). **Y**: restaura o último `.bak`.
- **START**: menu inicial. **SELECT segurado**: ajuda.
- **Toque**: na grade, 1º toque seleciona e 2º toque abre a página;
  barrinha lateral rola a grade; nos cards, toque só seleciona —
  **toque nunca clona direto** (clonar é pelo botão Clonar/A, com
  confirmação dupla).
- Botões da grade: **Jogo** (trocar o jogo de consulta), **Save**,
  **Geração** (filtro), **Ajuda**.

Fluxo: menu → ver sem save (escolher jogo) ou escolher save →
grade → página (3 Competitivo + 3 História) → confirmar 2× →
time/caixa → slot (avisa se ocupado, confirma 2×) → clone.

## Contorno vermelho (não injeta neste jogo)

Quem não pode ser injetado naquele jogo aparece igual aos demais,
**só com contorno vermelho** no quadro/célula da grade, no sprite
grande e nos cards — sem selo de texto na tela. Vale também para a
**forma** selecionada com X: forma não clonável (Gigantamax, Megas
novas, Paradoxo…) ou de geração maior que a do jogo (ex.: forma de
Alola no Black 2, Mega no Red/Blue) ganha contorno vermelho no
quadro e nos cards da página, e o clone é recusado sem escrever
nada. O sprite grande da página é o **sprite da forma** (289 sprites
de forma embutidos em `romfs/sprites/formas/`, mesma base da
Pokédex; 248 das 317 formas do Cloner têm sprite próprio — as
agrupadas, como letras do Unown e padrões, mostram o sprite da
espécie base com aviso na tela). Mapeamento em
`tools/mapear_sprites_formas.py` → `source/formas_sprite_data.h`. Na página, os cards
mostrados são os do primeiro jogo em que a espécie é legítima, com
o nome desse jogo no cabeçalho, só para consulta; o app **recusa e
não escreve nada** no save. A decisão final é sempre do gate do
PKSM-Core (`availableSpecies/Moves/Items/Abilities/Balls`,
`formCount` e `invalidTransferReason`), além da bitmask de
legitimidade da base 3+3.

## Segurança

- O PKX é construído **nativamente em cada geração**, nunca convertido
  entre gerações, e o core recalcula checksums e re-assina o save.
- **Backup `.bak` ANTES de qualquer escrita**, em
  `sdmc:/3ds/PokemonClone/backups/<Jogo>/<data-hora>/main.bak` — nunca
  na pasta do Checkpoint (o import do Checkpoint só aceita `main`).
- **Confirmação dupla** antes do destino e de novo no slot do time.
- **Verificação pós-escrita por releitura** (espécie, nível, shiny e
  DVs em Gen 1/2) + `checksumsValid()`. Se falhar, o `.bak` volta
  sozinho. Cada clone termina com `finishEditing()` + `checksumsValid()`.
- O clone é registrado na Pokédex do save.
- Gen 4/5 têm duas cópias de save: só a cópia ativa é re-assinada.
- Gen 1: sem nature, habilidade, item ou shiny; IVs viram DVs
  (`IV*15/31`) e EVs viram stat exp. Gen 2: a nature vem da EXP
  (nem toda nature é possível em todo nível) e o shiny trava os DVs.
- Gen 4: habilidade oculta **não entra** (não confirmada — o gate recusa).
- Formas Mega usam a Mega Stone conhecida; a base 3+3 é da forma
  base e a forma escolhida (X) é aplicada por cima, sempre com o
  gate do core conferindo antes de escrever.
- Unown tem 28 formas (A–Z, !, ?); em Gen 2 o shiny pode mudar a letra.

## Teste antes de usar de verdade

Teste primeiro num **save descartável**, um clone por vez, em cada
geração/jogo, sempre com backup do Checkpoint feito antes. Se o jogo
recusar o save, restaure o `.bak` (tecla **Y** no app) ou o backup do
Checkpoint. Detalhes em `docs/seguranca.md`.

## Compilar

Precisa do devkitARM + libctru + citro2d/citro3d. O workflow
`.github/workflows/build.yml` faz tudo: clona o PKSM-Core no commit
fixado `05f1be33c86d98ab379b7f0ae3db455e7782e50f`, copia as tabelas
Personal para `romfs/personal/`, extrai os 1.025 sprites de
`tools/sprites.zip` para `romfs/sprites/`, confere
`romfs/builds/builds.bin` e `romfs/bgm.wav`, compila e gera
`.3dsx` / `.smdh` / `.cia` (artefato `PokemonCloner`).
Checagem local sem devkit: `sh tools/check_sintaxe.sh`.

## Limitações conhecidas

- A reformulação Opção A + base 3+3 ainda não foi testada em 3DS
  real — siga o protocolo de teste acima (save descartável primeiro).
- O índice de forma (`alternativeForm`) segue a ordem das formas
  clonáveis no CSV; o gate do core é a rede de segurança, mas um
  índice errado clonaria a forma errada em vez de falhar.
- Variações marcadas como geradas são sugestões do modelo (papel,
  golpes legais no jogo), não curadoria manual; as curadas vêm
  marcadas na página.
- PK1 `nature()`/`shiny()` não confirmados; o app não aplica
  nature/shiny em Gen 1 e a interface não promete isso.

---


# Pokémon Cloner — Listas de clonagem (10 variações por espécie)

**Homebrew só de clonagem, base PKSM — por DarknessMetal7.**
Repositório: https://github.com/DarknessMetal7/Pokemon-Cloner

Este pacote é a **base de dados** do Pokémon Cloner: 10 builds prontos por
espécie (#1–#1025), para clonar no save — sem editar nada. O app mostra a
espécie, o usuário escolhe 1 das 10 variações e o app clona. Nada aqui é
enviado ao GitHub por este pacote.

## Créditos e licença

- **PKSM / PKSM-Core**: © FlagBrew, licenciado sob **GPL-3.0**. O Pokémon
  Cloner é um homebrew sobre o PKSM completo e mantém a licença e a
  atribuição. Repositório original: https://github.com/FlagBrew/PKSM
- **Listas, dados e gerador deste pacote**: DarknessMetal7, também GPL-3.0.
- Origem dos dados: pacote do fork PKSM
  (`pokemon-save-editor-pksmfull/` — gerador, `especies.csv`, `formas.csv`,
  `itens.csv`, `natures.csv`, `habilidades.csv`, `referencia/`), copiado e
  estendido de 5 para 10 variações. **Nada foi alterado no pksmfull.**

## As 10 variações

Cada espécie tem um build por papel — a coluna `variacao` (1–10) e a coluna
`papel` identificam qual é. Nível 100 em todos.

| Variação | Papel | Regra do build |
|---|---|---|
| 1 | **Físico** (Atacante Físico) | Golpes físicos, nature +Atk (Jolly/Adamant/Brave), item Choice (Band/Scarf) ou Life Orb |
| 2 | **Especial** (Atacante Especial) | Golpes especiais, nature +SpA (Timid/Modest/Quiet), item Choice (Specs/Scarf) ou Life Orb |
| 3 | **Defensor** | Nature +Def/+SpD, Leftovers, 252 HP + 252 na defesa mais baixa, Toxic |
| 4 | **Suporte** | Nature +Def/+SpD, Sitrus Berry, 252 HP + 252 na defesa mais alta, 1 STAB + 3 golpes de utilidade |
| 5 | **Setup** | Golpe de boost (Swords Dance/Dragon Dance/Nasty Plot/Calm Mind) + 2 STAB + 1 cobertura, Life Orb |
| 6 | **Scarf** | Choice Scarf sempre; nature +Spe (Jolly/Timid); 2 STAB + 1 cobertura + 1 pivot (U-turn físico / Volt Switch especial); 252 ataque + 252 Spe |
| 7 | **Trick Room** | Nature −Spe (Brave/Quiet); **IV de Spe = 0**; Trick Room + 2 STAB + 1 cobertura; Life Orb; 252 ataque + 252 HP |
| 8 | **Clima** | Habilidade de clima da espécie + golpes do clima + pedra do clima (Heat/Damp/Smooth/Icy Rock). Com setter (Drought/Drizzle/Sand Stream/Snow Warning): Weather Ball. Sem setter: o golpe que invoca o clima (Sunny Day/Rain Dance/Sandstorm/Hail). Sem habilidade de clima: o clima vem do tipo (fogo/grama→sol, água/elétrico→chuva, pedra/terra/aço→areia, gelo→neve; outros→chuva) |
| 9 | **Misto** | Atacante misto: nature +Spe sem abaixar ataque (Naive/Hasty); 1 STAB físico + 1 STAB especial + 1 cobertura física + 1 cobertura especial; EVs 252 Spe + 128 Atk + 126 SpA + 4 HP; Life Orb |
| 10 | **Duplas** (VGC) | Protect + 1 golpe em área (STAB se o tipo tiver, senão cobertura) + 1 STAB + 1 suporte de dupla (Fake Out, Helping Hand, Tailwind, Follow Me, Wide Guard, Rage Powder, Ally Switch, Quick Guard); Sitrus Berry; 252 HP + 252 ataque + 4 Spe |

- **Curado** = build revisado à mão, vindo da base
  `pokemon-save-editor-corrigido/source/listas.c` (30 competitivos). O
  gerador os usa **exatamente como estão** — não altera nada, só zera a
  forma (ver abaixo). Os 30 curados ocupam o papel correspondente a eles
  (classificação determinística em `scripts/gerar_listas.py`,
  `classificar_curado`): Físico 7, Especial 9, Defensor 4, Suporte 0,
  Setup 10. **Os papéis 6–10 são 100% gerados em todas as espécies.**
- **Gerado** = build criado por modelo a partir dos dados de
  `data/especies.csv` (tipos, habilidades e base stats). Os builds gerados
  estão **sempre marcados como `gerado`** na lista — nunca como curados.
  Os golpes são genéricos, adequados ao tipo e ao papel — **NÃO são a
  learnset real do Pokémon**. Um build gerado pode trazer um golpe que a
  espécie não aprende de verdade. O PKSM injeta mesmo assim (ele não
  valida learnset), então funciona no jogo, mas o build não é "legal" no
  sentido estrito. Revise antes de usar em torneio.

### Regras do modelo (detalhes)

- **Nature**: papéis 1/2/5 usam a nature do lado do build; 6 usa sempre
  +Spe; 7 usa sempre −Spe; 8 usa +Spe se a habilidade dobra a Speed no
  clima (Swift Swim/Chlorophyll/Sand Rush/Slush Rush) ou a espécie já é
  rápida (Spe ≥ 90), −Spe se é lenta (Spe ≤ 60), senão +Atk/+SpA; 9 usa
  Naive (Def ≥ SpD) ou Hasty; 10 usa Adamant/Modest (Jolly/Timid se
  Spe ≥ 110); 3/4 usam Impish/Bold/Careful/Calm conforme a defesa maior.
- **EVs**: total sempre ≤ 510. Papéis 1/2/5/8: 252 ataque + 252 Spe
  (rápido) ou HP (lento, Spe ≤ 60) + 4. Papel 3: 252 HP + 252 na defesa
  mais baixa + 4. Papel 4: 252 HP + 252 na defesa mais alta + 4. Papel 6:
  252 ataque + 252 Spe + 4 HP (sempre Spe). Papel 7: 252 ataque + 252 HP
  + 4 na defesa mais baixa. Papel 9: 252 Spe + 128 Atk + 126 SpA + 4 HP.
  Papel 10: 252 HP + 252 ataque + 4 Spe.
- **IVs**: 31 em tudo — exceto o papel 7 (Trick Room), com **Spe = 0**.
  Os curados mantêm os seus.
- **Item**: papel 3 Leftovers; 4 e 10 Sitrus Berry; 5, 7 e 9 Life Orb;
  6 Choice Scarf; 8 a pedra do clima. Choice item nunca vai com golpe de
  setup. (O Iron Ball não está em `referencia/itens_ids.csv`, por isso o
  papel 7 usa Life Orb.)
- **Habilidade**: sempre a primeira habilidade (`hab1`) — exceto o papel
  8, que usa a habilidade de clima da espécie (setter primeiro, depois a
  que se beneficia do clima; o slot 1/2/3 vai junto).
- **Forma**: sempre 0 (espécie base) nas 10250 linhas. Os 2 builds
  curados de forma (Rotom-Wash = 2, Landorus-Therian = 1) tiveram a forma
  zerada aqui — a forma é aplicada pelo app no momento da seleção, a
  partir de `data/formas_clone.csv`. Nome e descrição do build curado
  foram mantidos.

## Contagens (verificado 2026-12-04)

| | Total | Injetável | Vitrine |
|---|---|---|---|
| **Lista clone** (`lista_clone.csv`) | 10250 (1025 × 10) | 8070 | 2180 |
| por papel (cada um dos 10) | 1025 | 807 | 218 |
| por jogos — XY/ORAS/SM/USUM (#1–721) | 7210 | 7210 | 0 |
| por jogos — SM/USUM (#722–807) | 860 | 860 | 0 |
| por jogos — Gen 8/9 (#808–1025) | 2180 | 0 | 2180 |
| curados / gerados | 30 / 10220 | — | — |
| **Formas** (`formas_clone.csv`) | 290 | 118 | 172 |
| **História** (`lista_historia.csv`) | 1025 | — | — |

## Regra de vitrine (só de vitrine = não clona)

Nem tudo existe em todos os jogos. A regra vale para **espécies, itens,
natures, formas e habilidades**:

- **Espécies**: #1–#721 existem em XY/ORAS e SM/USUM; #722–#807 só em
  SM/USUM; **#808–#1025 (Gen 8 e Gen 9) são só vitrine no 3DS** — aparecem
  nas listas para consulta, com `injetavel_ou_vitrine = vitrine`, mas
  nenhum script as injeta e o app recusa cloná-las.
- **Itens**: cada item em `data/itens.csv` traz `injetavel` ou `vitrine`.
- **Natures**: as 25 existem desde a Gen 3 — todas injetáveis no 3DS.
- **Formas**: `data/formas_clone.csv` marca cada forma como injetável ou
  vitrine. Formas de jogos posteriores ao 3DS são vitrine.
- **Habilidades**: cada habilidade em `data/habilidades.csv` traz a
  geração de estreia e a marcação. Habilidades de Gen 8/9 são vitrine.

**Como a regra é aplicada na prática**: antes de clonar qualquer build, o
app (ou o script) chama `sav_check_value()` (função oficial do PKSM)
para a espécie, os 4 golpes, o item e a habilidade. Se qualquer um deles
não existir no jogo carregado, o build é **pulado sem escrever nada no
save** e contado como vitrine. A lista em CSV é a referência; o jogo
carregado é a autoridade final. Nos scripts, a função `add_build()`
retorna sem injetar e soma em `g_vit`; no app, `clone_build_injetavel()`
retorna 0 (ver abaixo).

## Formas (`data/formas_clone.csv`)

290 formas, herdadas de `data/formas.csv` do pacote do fork PKSM
(dex/forma/jogos/vitrine idênticos), com 2 colunas a mais:

- `variacoes`: sempre 10 — cada forma oferece as mesmas 10 variações.
- `deriva`: como os 10 builds da forma derivam dos builds da espécie
  base. Regra por categoria (o app aplica no momento da seleção, com os
  dados da forma vindos da PKSM-Core — tipo(s), habilidade(s) e base
  stats da forma):
  - **Mega** (91): tipo/habilidade/stats da Mega + item vira a Mega
    Stone correspondente.
  - **Regional — Alola/Galar/Hisui/Paldea** (63): tipo(s), habilidade(s)
    e stats da forma regional — os 10 builds são recalculados.
  - **Gigantamax** (33): mesmos 10 builds da base (o Gigantamax só muda
    o golpe G-Max dentro do jogo, não o build).
  - **Paradoxo** (18): são espécies próprias no dex — os 10 builds já
    estão em `lista_clone.csv` na própria espécie; a linha é só
    referência.
  - **Outras** (85, ex.: Rotom, Shaymin): tipo/habilidade/stats da forma
    aplicados sobre os 10 builds da base.

## Tabelas C do app (`source/`)

Geradas pelo script — **não editar à mão** (regenere com o gerador):

```
source/clone_data.h       <- struct CloneBuild + protótipos + JOGO_*
source/clone_data.c       <- clone_builds_for_species() + clone_build_injetavel()
source/clone_data_gen1.c  <- #1-151    (1510 builds)
source/clone_data_gen2.c  <- #152-251  (1000 builds)
source/clone_data_gen3.c  <- #252-386  (1350 builds)
source/clone_data_gen4.c  <- #387-493  (1070 builds)
source/clone_data_gen5.c  <- #494-649  (1560 builds)
source/clone_data_gen6.c  <- #650-721  ( 720 builds)
source/clone_data_gen7.c  <- #722-809  ( 880 builds)
source/clone_data_gen8.c  <- #810-905  ( 960 builds)
source/clone_data_gen9.c  <- #906-1025 (1200 builds)
```

```c
typedef struct {
    uint16_t dex;
    uint8_t  forma;            /* sempre 0 na lista clone (especie base) */
    uint8_t  variacao;         /* 1-10 */
    uint8_t  papel;            /* = variacao (1 Fisico ... 10 Duplas) */
    uint8_t  nature_id;        /* 0-24 */
    uint16_t habilidade_id;
    uint8_t  habilidade_slot;  /* 0 padrao, 1, 2 ou 3 (oculta) */
    uint16_t item_id;
    uint16_t golpes[4];        /* IDs 1-621 */
    uint8_t  ivs[6];           /* HP, Atk, Def, Spe, SpA, SpD */
    uint8_t  evs[6];           /* HP, Atk, Def, Spe, SpA, SpD */
    uint8_t  nivel;            /* sempre 100 */
    uint8_t  shiny;            /* 0 ou 1 */
    int8_t   genero;           /* -1 padrao, 0 macho, 1 femea, 2 sem genero */
    uint8_t  injetavel;        /* 1 = existe em algum jogo de 3DS */
    uint8_t  jogos;            /* bitmask JOGO_XY/JOGO_ORAS/JOGO_SM/JOGO_USUM */
} CloneBuild;

/* Os 10 builds da especie (NULL se dex fora de 1-1025; *count = 10). */
const CloneBuild *clone_builds_for_species(int dex, int *count);

/* 1 se pode clonar no jogo carregado, 0 se vitrine. jogo_id e um dos
 * JOGO_XY (1), JOGO_ORAS (2), JOGO_SM (4) ou JOGO_USUM (8). */
int clone_build_injetavel(const CloneBuild *b, int jogo_id);
```

Jogos de Gen 1/2 (Virtual Console) e Gen 4/5 (cartucho DS) **não usam
estas listas**: os builds são de Gen 6/7 (itens e golpes de
XY/ORAS/SM/USUM). O app trata esses saves pelo PKSM normal, sem a lista
de clone. A cobertura completa de gerações vem do PKSM em si — ver
`docs/seguranca.md`.

## Scripts picoC (`scripts/gen6/`, `scripts/gen7/`)

Os mesmos 10250 builds, como scripts do PKSM — mesmo formato do pacote
do fork (1 script por geração E variação, ~104–119 KB cada, ASCII puro,
só funções da API verificada em `docs/api-scripts-pksm.md`):

- 20 competitivos: `competitiva_gen6_v1_fisico.c` … `competitiva_gen6_v10_duplas.c`
  (721 builds cada) e `competitiva_gen7_v1_fisico.c` … `competitiva_gen7_v10_duplas.c`
  (807 builds cada);
- 2 de história: `historia_gen6.c` (721) e `historia_gen7.c` (807).

Uso: no PKSM, Menu Principal → Scripts, escolha a caixa de destino
(1–25 na Gen 6, 1–27 na Gen 7). Cada caixa recebe 30 builds, em ordem de
Dex. Builds de vitrine são pulados sem escrever nada. Depois de rodar,
**salve o jogo no PKSM** (botão de salvar). Com os scripts, o fork PKSM
pode ser atualizado para 10 variações depois — basta copiar estes 20
arquivos para `scripts/xy/`, `scripts/oras/`, `scripts/sm/` e
`scripts/usum/` (ou embuti-los no build pelo `genScripts.py`), no lugar
dos 10 scripts de 5 variações do pacote atual.

## Arquivos do pacote

```
pokemon-clone-homebrew/
├── README.md                    <- este arquivo
├── icon.png                     <- icone 48x48 (escolhido pelo Guigo)
├── data/
│   ├── especies.csv             <- 1025 especies (#1-1025)
│   ├── formas.csv               <- 290 formas (base, do pacote PKSM)
│   ├── formas_clone.csv         <- 290 formas + derivacao dos 10 builds
│   ├── itens.csv                <- 238 itens (injetavel/vitrine)
│   ├── natures.csv              <- 25 natures
│   ├── habilidades.csv         <- 314 habilidades
│   ├── lista_clone.csv          <- lista clone completa (10250 builds)
│   └── lista_historia.csv       <- lista historia completa (1025 builds)
├── referencia/
│   ├── moves.csv                <- golpes 1-621 (id = ID do golpe)
│   ├── habilidades_ids.csv      <- habilidade -> ID
│   └── itens_ids.csv            <- item seguravel -> ID
├── scripts/
│   ├── gerar_listas.py          <- gerador das listas + formas + tabelas C + scripts
│   ├── gen6/                    <- 10 competitivos + 1 historia (Gen 6)
│   └── gen7/                    <- 10 competitivos + 1 historia (Gen 7)
├── source/
│   ├── clone_data.h             <- struct CloneBuild + prototipos
│   ├── clone_data.c             <- funcoes de consulta
│   └── clone_data_gen1.c ... clone_data_gen9.c
└── docs/
    ├── ESPECIFICACAO-rascunho.md <- especificacao inicial do projeto
    ├── api-scripts-pksm.md      <- API de scripts do PKSM (verificada no codigo)
    └── seguranca.md             <- pesquisa de seguranca (nao corromper o save)
```

### Colunas das listas (`lista_clone.csv` / `lista_historia.csv`)

As mesmas da `lista_competitiva.csv` do pacote do fork PKSM:

`dex, nome, tipo1, tipo2, lista, variacao, papel, curado_ou_gerado, nivel,
forma, nature, nature_id, habilidade, habilidade_id, habilidade_slot,
item, item_id, golpes, golpes_ids, ivs, evs, shiny, genero,
injetavel_ou_vitrine, jogos, descricao`

- `variacao`: 1–10 na clone (1 Físico, 2 Especial, 3 Defensor, 4 Suporte,
  5 Setup, 6 Scarf, 7 Trick Room, 8 Clima, 9 Misto, 10 Duplas); sempre 1
  na história.
- `papel`: `Fisico`, `Especial`, `Defensor`, `Suporte`, `Setup`,
  `Scarf`, `TrickRoom`, `Clima`, `Misto` ou `Duplas` na clone.
- `ivs` / `evs`: na ordem HP, Atk, Def, Spe, SpA, SpD, separados por `;`.
- `golpes` / `golpes_ids`: os 4 golpes, separados por `;`.
- `genero`: `0` macho, `1` fêmea, `2` sem gênero (só nos curados);
  `padrao` nos gerados (o script não define gênero).
- `injetavel_ou_vitrine`: `injetavel` (#1–#807) ou `vitrine` (#808+).
- `jogos`: `XY/ORAS/SM/USUM` (#1–#721), `SM/USUM` (#722–#807) ou
  `nenhum jogo de 3DS (Gen 8/9) — so vitrine` (#808+).

## Regenerar tudo

```bash
python3 scripts/gerar_listas.py [--listas-c CAMINHO]
```

O gerador lê `data/*.csv` + `referencia/*.csv` + a base curada
(`../pokemon-save-editor-corrigido/source/listas.c`, ou outro caminho
passado como argumento) e reescreve `data/lista_clone.csv` (10250
linhas), `data/lista_historia.csv` (1025 linhas),
`data/formas_clone.csv` (290 formas), as tabelas C em `source/` e os 22
scripts `.c`. Ele **valida tudo** antes de escrever (IDs de
golpes/habilidades/itens, EVs ≤ 510, IVs ≤ 31, natures, builds curados
contra os CSVs, as 10 variações por espécie, nenhuma espécie com duas
variações iguais, forma 0 em todas as linhas) e **aborta com erro claro**
se algo estiver inconsistente — nada é inventado em silêncio. Ele também
verifica sozinho que os scripts usam **só funções da API verificada**
(ver `docs/api-scripts-pksm.md`).

## Segurança (não corromper o save)

- Injecção pela PKSM-Core (`pkx_generate` → `pkx_set_value` →
  `sav_inject_pkx`, conforme `docs/api-scripts-pksm.md`): o core
  recalcula checksums/assinaturas do save inteiro. Detalhes, riscos por
  geração e o que ainda precisa confirmar: `docs/seguranca.md`.
- **Antes de clonar: backup do save no Checkpoint.** Teste primeiro num
  save descartável, com backup. Se a verificação depois da clonagem
  falhar, restaure o backup e não escreva nada.
- O app só clona — não há edição de Pokémon. Um build de vitrine nunca
  é escrito no save.

## Fontes (oficiais primeiro)

- **Espécies, tipos, habilidades e base stats**: dados dos jogos oficiais
  (via PokeAPI, que espelha os dados dos jogos) + Pokédex oficial
  (https://www.pokemon.com/br/pokedex/) para conferência.
- **Compatibilidade com os jogos**: dados dos próprios jogos (via
  PKSM-Core) como fonte técnica principal; listas do Pokémon HOME e da
  Pokédex oficial como conferência. Bulbapedia/Serebii só como apoio e,
  quando usados, o dado fica marcado como vitrine até confirmação.
- **Golpes (IDs 1–621)**: `referencia/moves.csv`, extraído de
  `database.c` (MOVE_NAMES) do editor V1, cujos IDs foram conferidos na
  base veekun/pokedex (moves.csv).
- **Habilidades (IDs)**: a ordem das linhas de `data/habilidades.csv` **é**
  o ID numérico — verificado contra os 59 IDs de ABILITY_TABLE do editor
  V1 (0 divergências).
- **Itens (IDs)**: `referencia/itens_ids.csv`, extraído de ITEM_TABLE do
  editor V1 (IDs conferidos em items.csv).
- **API de scripts do PKSM**: `docs/api-scripts-pksm.md` — verificada no
  **código-fonte** do PKSM (commit `9cad156`), não na wiki (que está
  desatualizada em vários pontos).

## Limitações conhecidas

- **Não testado em save real nem no 3DS.** As listas e os scripts seguem
  a API verificada no código-fonte do PKSM, mas só o teste no console
  confirma o comportamento. Teste primeiro num save descartável, com
  backup do Checkpoint.
- **Builds gerados não são learnset real** (ver acima). São modelos por
  tipo/papel, marcados como `gerado`.
- **Efeitos das habilidades em `data/habilidades.csv` estão em inglês**
  (vindos da fonte de dados) — tradução para pt-BR pendente. Os nomes das
  habilidades são os oficiais em inglês (os jogos de 3DS não têm pt-BR).
- **Gerações de estreia dos itens** em `data/itens.csv` foram atribuídas
  a partir de listas oficiais de estreia dos itens. Se algum item tiver a
  estreia errada, a marcação injetável/vitrine dele pode estar errada —
  o `sav_check_value()` no 3DS é a autoridade final.
- **Gengar #94 (curado)**: o build usa **Levitate (ID 26)**, que era a
  habilidade do Gengar na Gen 6. Na Gen 7, o Gengar tem **Cursed Body**.
  O build foi mantido como está em `listas.c`; num save de SM/USUM, o
  script pode injetar um Gengar com uma habilidade que ele não tem
  naquela geração (o PKSM não valida isso). Revisar na próxima curadoria.
- **Landorus #645 forma Therian (curado)**: o build usa **Intimidate
  (ID 22)**, que é a habilidade da forma Therian. `data/especies.csv` só
  lista as habilidades da forma Incarnate (Sand Force / Sheer Force),
  por isso o gerador emite um aviso — o build está certo para a forma.
  Faltam habilidades por forma em `especies.csv`. Na lista clone a forma
  foi zerada (ver "Forma" acima); a forma Therian volta a ser aplicada
  pelo app via `formas_clone.csv`.
- **Ferrothorn #598 (curado)**: `genero = 2` (sem gênero) em `listas.c`,
  mas Ferrothorn tem gênero 50%/50%. Dado mantido como está; corrigir
  para `0` na revisão.
- **Habilidade slot 0 nos curados**: 18 dos 30 builds curados trazem
  `habilidade_slot = 0` em `listas.c` (o V1 não definia o slot). Nas
  tabelas C, 0 significa "padrão — usar a habilidade pelo ID, sem
  especificar o slot". Os gerados sempre usam slot 1 (hab1), 2 ou 3
  (só o papel 8 usa slot 2/3, quando a habilidade de clima não é a hab1).
- **"Mewtwoite"**: o `database.c` do editor V1 grafa a Mega Stone como
  "Mewtwoite", sem o "n". O nome oficial é **"Mewtwonite"** — e é assim
  que está escrito em `data/itens.csv`. Registrado aqui só como anotação.
- **Papel 8 (Clima) sem habilidade de clima**: 843 das 1025 espécies não
  têm habilidade de clima (só 16 têm setter e 166 têm uma que se
  beneficia do clima). Nessas 843, o build usa o golpe que invoca o clima
  do tipo + a pedra do clima — funciona, mas o Pokémon não invoca o clima
  sozinho ao entrar em batalha.
- **Música e efeitos sonoros**: fase futura, depois que os homebrews
  funcionarem.

## Verificação feita (2026-12-04)

- Gerador rodado com sucesso: lista clone com 10250 builds (1025
  espécies × 10 variações; 30 curados + 10220 gerados — injetáveis 8070,
  vitrine 2180; 807/218 em cada um dos 10 papéis) e lista de história com
  1025 builds (30 curados + 995 gerados, **idêntica byte a byte** à do
  pacote do fork PKSM).
- 22 scripts gerados (20 competitivos + 2 história): 721 builds Gen 6,
  807 builds Gen 7 cada; todos ASCII puro, só funções da API verificada,
  ~104–107 KB (Gen 6) e ~116–119 KB (Gen 7) cada.
- Tabelas C compiladas com `gcc -std=c99 -Wall -Wextra` (sem warnings)
  e testadas com um main stub: `clone_builds_for_species()` retorna os
  10 builds (count=10) para #1–#1025 e NULL para dex fora do intervalo;
  `clone_build_injetavel()` retorna 1/0 conforme o jogo (ex.: #750
  injeta em USUM mas não em XY; #900 não injeta em nenhum jogo de 3DS).
- Amostragem conferida à mão: **30 curados** campo a campo contra a
  `lista_competitiva.csv` do pksmfull (0 diferenças, fora as colunas
  `lista` e `forma`) e **10 gerados** (Bulbasaur v6–v10, Pikachu v8,
  Tyranitar v8, Pelipper v8, Charizard v8) — todos batem com as regras
  dos papéis (incl. IV Spe 0 no Trick Room, Chlorophyll slot 3 no
  Bulbasaur v8, Drizzle slot 2 no Pelipper v8, Weather Ball nos setters).
- 0 builds gerados com EV/IV/golpes inválidos; 0 violações das regras
  por papel nos 10220 gerados; nenhuma espécie tem duas variações iguais.
- Avisos do gerador (4, builds mantidos como estão): Gengar Levitate,
  Landorus Intimidate (ver Limitações) + forma zerada em Rotom-Wash e
  Landorus-Therian (ver "Forma" acima).
- **Nenhuma espécie/papel deixou de ser gerado**: as 1025 espécies têm
  as 10 variações.
