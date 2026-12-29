#---------------------------------------------------------------------------------
# Pokemon Cloner - Makefile (baseado no Makefile do devkitPro)
#---------------------------------------------------------------------------------
.SUFFIXES:

ifeq ($(strip $(DEVKITARM)),)
$(error "Please set DEVKITARM in your environment. export DEVKITARM=<path to>devkitARM")
endif

TOPDIR ?= $(CURDIR)
include $(DEVKITARM)/3ds_rules

#---------------------------------------------------------------------------------
# TARGET is the name of the output
# BUILD is the directory where object files & intermediate files will be placed
# SOURCES is a list of directories containing source code
# DATA is a list of directories containing data files
# INCLUDES is a list of directories containing header files
#---------------------------------------------------------------------------------
TARGET := PokemonCloner
BUILD := build
# PKSM-Core: alem do nosso source/, compila o core (baixado pelo
# workflow do Actions com git clone no pin fixado, ver
# .github/workflows/build.yml) e o memecrypto (submodulo do core).
# Diretorios exatamente como o README de reuso do core pede:
# "memecrypto" e "source e todos os seus subdiretorios".
SOURCES := source \
           core/source \
           core/source/i18n \
           core/source/personal \
           core/source/pkx \
           core/source/sav \
           core/source/utils \
           core/source/wcx \
           core/memecrypto
# DATA vazio de proposito: data/*.csv sao ENTRADAS dos geradores
# (scripts/gerar_listas.py -> source/clone_data*.c;
# tools/gen_tables.py -> source/names.h, source/formas_data.h) e NAO
# sao dados de runtime — o app nunca le CSV (as tabelas ja estao
# compiladas em source/, e o unico dado embutido e o sprites.t3x).
# O template devkitPro trata DATA como arquivos binarios a embutir
# (OFILES_BIN) e so tem regra bin2o para %.bin/%.t3x: com
# DATA := data o make exigia especies.csv.o etc. sem regra nenhuma
# e o build #1 do Cloner falhava com "No rule to make target
# 'especies.csv.o'". (O V2 tem a mesma linha DATA := data, mas la
# o diretorio data/ nem existe — o wildcard nao acha nada — por
# isso o make dele passava.)
DATA :=
# romfs: o PKSM-Core le as tabelas Personal de romfs:/personal/
# (ver include/PKSMCORE_CONFIG.h). O diretorio romfs/ e empacotado
# no .3dsx pelo 3dsxtool (--romfs, abaixo) e no .cia pelo makerom
# (-romfs build/romfs.bin, no build.yml). Os arquivos personal*
# sao copiados para romfs/personal/ pelo workflow do Actions (ou
# por tools/populate-romfs.sh localmente) ANTES do make — sem eles
# o clone falha no 3DS.
ROMFS := romfs
# gfx: top.png/bottom.png/logo_team.png (gfx/sprites.t3s, logo AO
# FIM = indice 2, sem deslocar top=0/bottom=1) sao convertidos pelo
# tex3ds em sprites.t3x e embutidos no executavel pelo bin2o
# (mesmo padrao do Tomodachi Life Save Editor V4.3). Nada precisa
# ser copiado para o SD.
GRAPHICS := gfx
GFXBUILD := $(BUILD)
# Include dirs do core: memecrypto + include E TODOS os
# subdiretorios de include/ (enums, personal, pkx, sav, utils,
# wcx) — exatamente como o 3ds/Makefile do proprio PKSM faz.
# O README do core diz que bastam "memecrypto" e "include", mas
# isso esta desatualizado: varios .cpp do core incluem headers SEM
# o prefixo do subdiretorio (ex.: core/source/sav/Sav2.cpp:28,
# `#include "GameVersion.hpp"`, que mora em
# core/include/enums/GameVersion.hpp). Sem os subdiretorios no
# path, o build #15 do Pokemon Save Editor (run 47452185642)
# falhou em Sav2.o com "fatal error: GameVersion.hpp: No such
# file or directory" — depois de compilar i18n e PK1-PK9, que so
# usam includes com prefixo ("sav/...", "pkx/...", "utils/...",
# "wcx/..."). Nosso include/ vem primeiro: e la que esta o
# PKSMCORE_CONFIG.h (define _PKSMCORE_GETLINE_FUNC; ver o arquivo).
INCLUDES := include \
            core/include \
            core/include/enums \
            core/include/personal \
            core/include/pkx \
            core/include/sav \
            core/include/utils \
            core/include/wcx \
            core/memecrypto

APP_TITLE := Pokemon Cloner
APP_DESCRIPTION := Clone Pokemon prontos p/ o save (Gen 1/2/4/5/6/7)
APP_AUTHOR := DarknessMetal7
ICON := icon.png

#---------------------------------------------------------------------------------
# options for code generation
#---------------------------------------------------------------------------------
ARCH := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft

CFLAGS := -g -O2 -w -mword-relocations -ffunction-sections -fdata-sections $(ARCH)
CFLAGS += -Wno-error -Wno-format -Wno-int-conversion -Wno-misleading-indentation -Wno-unused-parameter -Wno-unused-variable
# -D_GNU_SOURCE=1: mesmo flag do 3ds/Makefile do proprio PKSM
# (CFLAGS += $(INCLUDE) -D__3DS__ -D_GNU_SOURCE=1). Ele expoe as
# funcoes POSIX da newlib, mas SOZINHO nao resolveu o erro do
# template load<T> do core (build #11 do Pokemon Save Editor, run
# 47448987210): o "getline" padrao nao e declarado no TU mesmo com
# o flag. O conserto e o _PKSMCORE_GETLINE_FUNC como "__getline" em
# include/PKSMCORE_CONFIG.h (mesmo que o PKSM faz no config dele).
CFLAGS += $(INCLUDE) -D__3DS__ -DARM11 -D_3DS -D_GNU_SOURCE=1

# O core exige C++20 (concepts, std::span, ranges, etc.).
# SEM -fno-rtti/-fno-exceptions: o shim protege as chamadas ao core
# com try/catch, e o proprio README do core diz que ele so pode
# lancar excecao na descriptografia de Gen 8, que nunca usamos.
# Manter excecoes habilitadas e o comportamento seguro aqui.
CXXFLAGS := $(CFLAGS) -std=gnu++20

ASFLAGS := -g $(ARCH)

LDFLAGS = -specs=3dsx.specs -g $(ARCH) -Wl,-Map,$(notdir $*.map)

LIBS := -lcitro2d -lcitro3d -lctru -lm

#---------------------------------------------------------------------------------
# list of directories containing libraries, this must be the top level
# containing include and lib
#---------------------------------------------------------------------------------
LIBDIRS := $(PORTLIBS) $(CTRULIB)

#---------------------------------------------------------------------------------
# no real need to edit anything past this point unless you need to add additional
# rules for different file extensions
#---------------------------------------------------------------------------------
ifneq ($(BUILD),$(notdir $(CURDIR)))
#---------------------------------------------------------------------------------

export OUTPUT := $(CURDIR)/$(TARGET)
export TOPDIR := $(CURDIR)
export VPATH := $(foreach dir,$(SOURCES),$(CURDIR)/$(dir)) $(foreach dir,$(DATA),$(CURDIR)/$(dir)) $(foreach dir,$(GRAPHICS),$(CURDIR)/$(dir))
export DEPSDIR := $(CURDIR)/$(BUILD)

CFILES := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
CPPFILES := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp)))
SFILES := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.s)))
BINFILES := $(foreach dir,$(DATA),$(notdir $(wildcard $(dir)/*.*)))
GFXFILES := $(foreach dir,$(GRAPHICS),$(notdir $(wildcard $(dir)/*.t3s)))
T3XFILES := $(GFXFILES:.t3s=.t3x)

ifeq ($(strip $(CPPFILES)),)
export LD := $(CC)
else
export LD := $(CXX)
endif

export OFILES_SOURCES := $(CPPFILES:.cpp=.o) $(CFILES:.c=.o) $(SFILES:.s=.o)
export OFILES_BIN := $(addsuffix .o,$(BINFILES)) $(addsuffix .o,$(T3XFILES))
export OFILES := $(OFILES_BIN) $(OFILES_SOURCES)
export HFILES := $(addsuffix .h,$(subst .,_,$(BINFILES))) $(GFXFILES:.t3s=.h) $(T3XFILES:.t3x=_t3x.h)
# ^ o ultimo termo e a header gerada pelo bin2o (build/sprites_t3x.h),
# incluida por source/main.c: sem ela em HFILES, o make poderia tentar
# compilar main.c antes de gerar a header (o template padrao so lista
# a header do tex3ds, sprites.h, porque os projetos dele nao incluem
# a header do bin2o).

export INCLUDE := $(foreach dir,$(INCLUDES),-I$(CURDIR)/$(dir)) $(foreach dir,$(LIBDIRS),-I$(dir)/include) -I$(CURDIR)/$(BUILD)
export LIBPATHS := $(foreach dir,$(LIBDIRS),-L$(dir)/lib)
export _3DSXDEPS := $(if $(NO_SMDH),,$(OUTPUT).smdh)

ifeq ($(strip $(ICON)),)
icons := $(wildcard *.png)
ifneq (,$(findstring $(TARGET).png,$(icons)))
export APP_ICON := $(TOPDIR)/$(TARGET).png
else
ifneq (,$(findstring icon.png,$(icons)))
export APP_ICON := $(TOPDIR)/icon.png
endif
endif
else
export APP_ICON := $(TOPDIR)/$(ICON)
endif

ifeq ($(strip $(NO_SMDH)),)
export _3DSXFLAGS += --smdh=$(CURDIR)/$(TARGET).smdh
endif

# romfs: mesmo padrao do Makefile do PKSM — empacota o diretorio
# romfs/ dentro do .3dsx. Sem isto, romfsInit() no app nao encontra
# romfs:/personal/ e o core nao acha as tabelas.
ifneq ($(strip $(ROMFS)),)
export _3DSXFLAGS += --romfs=$(CURDIR)/$(ROMFS)
endif

.PHONY: all clean

#---------------------------------------------------------------------------------
all: $(BUILD)
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile

$(BUILD):
	@mkdir -p $@

#---------------------------------------------------------------------------------
clean:
	@echo clean ...
	@rm -fr $(BUILD) $(TARGET).3dsx $(OUTPUT).smdh $(TARGET).elf

#---------------------------------------------------------------------------------
else

#---------------------------------------------------------------------------------
$(OUTPUT).3dsx : $(OUTPUT).elf $(_3DSXDEPS)
$(OFILES_SOURCES) : $(HFILES)
$(OUTPUT).elf : $(OFILES)
%.bin.o %_bin.h : %.bin
	@echo $(notdir $<)
	@$(bin2o)
.PRECIOUS: %.t3x
%.t3x.o %_t3x.h : %.t3x
	@echo $(notdir $<)
	@$(bin2o)
%.t3x %.h : %.t3s
	@echo $(notdir $<)
	@tex3ds -i $< -H $*.h -o $*.t3x
-include $(DEPSDIR)/*.d

#---------------------------------------------------------------------------------------
endif
#---------------------------------------------------------------------------------------
