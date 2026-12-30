# qtclient — CipSoft-compatible Qt/QML Tibia client
# Cargo-like: make [<component>] <lifecycle>
#   components: desktop (default) | launcher | browser
#   lifecycles: build | run | check | test | clean | install | doc | package | publish
#
# Bare (default): CipSoft's client only. `desktop run` starts the client binary.
# `launcher run` starts the launcher with this checkout's client; `demo-run` is
# CipSoft's Update/Play path. WITH_MOD=1 + QTCLIENT_MOD=<dir> adds an out-of-tree Mod.
# Optional per-checkout settings: local.env.sh (scripts/lifecycle/lib/local-env.sh).
SHELL := /bin/bash
.SHELLFLAGS := -eu -o pipefail -c

HERE := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))
LIFEDIR := $(HERE)/scripts/lifecycle

WITH_MOD ?= 0
APP_COMPONENTS := desktop launcher browser
APP_LIFECYCLES := build run check test clean install doc package publish
APP_DEFAULT_COMPONENT := desktop

.DEFAULT_GOAL := help

.PHONY: help setup qt \
	tibia-dump-smoke tibia-android tibia-ios \
	demo-package demo-run \
	$(APP_COMPONENTS) $(APP_LIFECYCLES) _cargo

# Platform of the demo package (override: make demo-package DEMO_PLATFORM=linux-x64).
ifeq ($(shell uname -s),Darwin)
  DEMO_PLATFORM ?= macos-arm64
else ifeq ($(OS),Windows_NT)
  DEMO_PLATFORM ?= windows-x64
else
  DEMO_PLATFORM ?= linux-x64
endif
DEMO_OUT ?= $(HERE)/dist/demo

help:
	@echo "qtclient — cargo-like CLI"
	@echo "  make <component> <lifecycle>   component: desktop|launcher|browser (default desktop)"
	@echo "  make <lifecycle>               same with default component"
	@echo ""
ifeq ($(WITH_MOD),1)
	@echo "  WITH_MOD=1 mode (with the Mod in QTCLIENT_MOD)"
	@echo "  QTCLIENT_MOD=$(QTCLIENT_MOD)"
	@echo "  make desktop install  SDK → Mod MODULE (native/mod.*) → build + mods/<id>"
	@echo "  make launcher install bare launcher install, then the Mod's brand"
	@echo "  make browser install  wasm SDK → Mod static-ABI .a → tibia.wasm + mods/<id>"
	@echo "  make package          SDK → Mod → build with QTCLIENT_MOD_PREFIXES (no Mod install step)"
	@echo "  make desktop run      client binary (disk QML / F5; ARGS=…)"
	@echo "  make launcher run     the Mod's launcher run"
	@echo "  DEV desktop: disk QML from QTCLIENT_MOD (edit qml/overrides; F5 clears cache)"
	@echo "  Bare-only smoke: the same commands without WITH_MOD=1"
else
	@echo "  make desktop build    desktop tibia (DEV=1 → disk QML; NO_MODS=1 skips Mods)"
	@echo "  make desktop run      client binary (--no-mods; ARGS=…)"
	@echo "  make desktop check    --check-qml"
	@echo "  make desktop install  build + QTCLIENT_POST_INSTALL hook"
	@echo "  make launcher build   CipSoft launcher (bare brand)"
	@echo "  make launcher install build the bare launcher"
	@echo "  make launcher run     bare launcher; Play starts the built client (ARGS=…)"
	@echo "  make demo-package     stage demo Release (our package + CipSoft assetsurl + mods/default)"
	@echo "  make demo-run         launcher with demo release (Play → client + mods/default)"
	@echo "  make browser build    qtclient browser build (needs make qt WASM=1; optional QTCLIENT_MOD_PREFIXES)"
	@echo "  make browser install  build + QTCLIENT_POST_INSTALL hook"
	@echo "  make package          PACKAGE_KIND=sdk|desktop|wasm (sdk = QtClientSdk: abi/ + cmake config)"
	@echo "  scripts/lifecycle/build/sdk.sh [--wasm]  Mod SDK → build/qtclient-sdk/<desktop|wasm>"
	@echo "  make publish          ORAS push PACKAGE_OUT to ghcr.io/…/client-*"
	@echo "  With a Mod:           WITH_MOD=1 QTCLIENT_MOD=<mod dir> make …"
	@echo "  make clean            wipe desktop+launcher+browser build trees"
	@echo "  make desktop clean    wipe desktop client trees only"
endif
	@echo ""
	@echo "  make qt               CIP Qt (WASM=1 + emsdk)"

# --- cargo-like multi-word goals ---
_cargo_words := $(filter $(APP_COMPONENTS) $(APP_LIFECYCLES),$(MAKECMDGOALS))
_cargo_comp := $(firstword $(filter $(APP_COMPONENTS),$(_cargo_words)))
_cargo_life := $(firstword $(filter $(APP_LIFECYCLES),$(_cargo_words)))
_bare_clean := $(and $(filter clean,$(MAKECMDGOALS)),$(if $(filter $(APP_COMPONENTS),$(MAKECMDGOALS)),,1))
ifeq ($(_cargo_comp),)
  _cargo_comp := $(APP_DEFAULT_COMPONENT)
endif

ifneq ($(filter $(APP_COMPONENTS),$(MAKECMDGOALS)),)
$(foreach c,$(filter $(APP_COMPONENTS),$(MAKECMDGOALS)),$(eval .PHONY: $(c))$(eval $(c): ; @:))
endif

ifneq ($(_bare_clean),)
.PHONY: clean
clean:
ifeq ($(WITH_MOD),1)
	@test -n "$(QTCLIENT_MOD)" || { echo "[qtclient] WITH_MOD=1 needs QTCLIENT_MOD" >&2; exit 1; }
	@bash "$(QTCLIENT_MOD)/scripts/lifecycle/clean/clean.sh"
else
	@bash "$(LIFEDIR)/clean/all.sh"
endif
else
ifneq ($(_cargo_life),)
.PHONY: $(_cargo_life)
$(_cargo_life):
	@$(MAKE) -f "$(HERE)/Makefile" _cargo COMP=$(_cargo_comp) LIFE=$(_cargo_life) \
		WITH_MOD="$(WITH_MOD)" QTCLIENT_MOD="$(QTCLIENT_MOD)" \
		$(if $(CLIENT_SDK),CLIENT_SDK="$(CLIENT_SDK)",) \
		$(if $(DEV),DEV=$(DEV),) $(if $(DEBUG),DEBUG=$(DEBUG),) $(if $(ARGS),ARGS="$(ARGS)",)
endif
endif

# Map Make component → lifecycle script stem (browser → wasm scripts on disk).
# desktop run → client binary; launcher run → launcher.
_cargo:
	@comp="$(COMP)"; life="$(LIFE)"; \
	case "$$comp" in \
	  desktop) target=desktop ;; \
	  browser) target=wasm ;; \
	  launcher) target=launcher ;; \
	  *) echo "[qtclient] unknown component $$comp (want desktop|launcher|browser)" >&2; exit 1 ;; \
	esac; \
	if [[ "$(WITH_MOD)" == "1" ]]; then \
	  mod_dir="$(QTCLIENT_MOD)"; \
	  if [[ -z "$$mod_dir" || ! -f "$$mod_dir/client/mod.json" ]]; then \
	    echo "[qtclient] WITH_MOD=1 needs QTCLIENT_MOD with client/mod.json" >&2; \
	    exit 1; \
	  fi; \
	  case "$$life" in \
	    build|install|package) \
	      test -f "$$mod_dir/client/mod.json" || { echo "[qtclient] missing $$mod_dir/client/mod.json" >&2; exit 1; }; \
	      test -f "$$mod_dir/scripts/lifecycle/build/mod.sh" || { echo "[qtclient] Mod has no scripts/lifecycle/build/mod.sh" >&2; exit 1; }; \
	      if [[ -n "$(DEV)" ]]; then _dev="$(DEV)"; \
	      elif [[ "$$comp" == desktop ]]; then _dev=1; \
	      else _dev=""; fi; \
	      _plat=desktop; _wasm=""; \
	      if [[ "$$comp" == browser ]]; then _plat=wasm; _wasm=--wasm; fi; \
	      if [[ "$$comp" == launcher ]]; then _prefix=""; else \
	        sdk="$(HERE)/build/qtclient-sdk/$$_plat"; \
	        echo "[qtclient] 1/3 SDK ($$_plat) → $$sdk"; \
	        QTCLIENT_SDK_DIR="$$sdk" bash "$(LIFEDIR)/build/sdk.sh" $$_wasm >/dev/null || exit 1; \
	        echo "[qtclient] 2/3 Mod against the SDK only ($$mod_dir)"; \
	        QTCLIENT_SDK_DIR="$$sdk" QTCLIENT_ROOT="$(HERE)" DEBUG="$(DEBUG)" \
	          bash "$$mod_dir/scripts/lifecycle/build/mod.sh" $$_wasm || exit 1; \
	        _prefix="$$mod_dir/build/$$_plat/install"; \
	      fi; \
	      _life="$$life"; [[ "$$life" == package ]] && _life=build; \
	      echo "[qtclient] 3/3 build $$comp $$_life (QTCLIENT_MOD_PREFIXES=$$_prefix)"; \
	      NO_MODS=0 QTCLIENT_MOD_PREFIXES="$$_prefix" QTCLIENT_DEV_MOD_SOURCES="$$mod_dir/client" \
	        COMP="$$comp" DEV="$$_dev" DEBUG="$(DEBUG)" \
	        bash "$(LIFEDIR)/$$_life/$$target.sh" || exit 1; \
	      if [[ "$$life" != package ]]; then \
	        COMP="$$comp" DEV="$$_dev" DEBUG="$(DEBUG)" \
	          CLIENT_BUILT=1 QTCLIENT_ROOT="$(HERE)" \
	          bash "$$mod_dir/scripts/lifecycle/install/$$target.sh"; \
	      fi ;; \
	    run) \
	      COMP="$$comp" QTCLIENT_ROOT="$(HERE)" \
	        $(if $(ARGS),ARGS="$(ARGS)",) \
	        bash "$$mod_dir/scripts/lifecycle/run/$$target.sh" ;; \
	    check) bash "$$mod_dir/scripts/lifecycle/check/check.sh" ;; \
	    clean) bash "$$mod_dir/scripts/lifecycle/clean/clean.sh" ;; \
	    doc) echo "[qtclient] WITH_MOD Mod: $$mod_dir (mod.json + qml + overrides)" ;; \
	    test|publish) \
	      echo "[qtclient] WITH_MOD=1: $$life is bare-only — run it without WITH_MOD=1" >&2; \
	      exit 1 ;; \
	    *) echo "[qtclient] unknown WITH_MOD $$comp $$life"; exit 1 ;; \
	  esac; \
	  exit 0; \
	fi; \
	case "$$life" in \
	  package|publish) target="$(if $(PACKAGE_KIND),$(PACKAGE_KIND),sdk)" ;; \
	  doc) target=help ;; \
	esac; \
	script="$(LIFEDIR)/$$life/$$target.sh"; \
	test -f "$$script" || { echo "[qtclient] missing $$script (comp=$$comp life=$$life target=$$target)" >&2; exit 1; }; \
	COMP="$$comp" DEV="$(DEV)" DEBUG="$(DEBUG)" ARGS="$(ARGS)" \
	  PACKAGE_KIND="$(if $(PACKAGE_KIND),$(PACKAGE_KIND),sdk)" \
	  PLATFORM="$(PLATFORM)" BIN_DIR="$(BIN_DIR)" PACKAGE_OUT="$(PACKAGE_OUT)" \
	  REGISTRY="$(REGISTRY)" \
	  bash "$$script"

demo-package:
	@comp_bin=$$(bash -c 'source "$(HERE)/scripts/lifecycle/lib/desktop-paths.sh"; qtclient_desktop_paths "$(HERE)"; dirname "$$QTCLIENT_CLIENT_BIN"'); \
	  if [[ ! -d "$$comp_bin" ]]; then \
	    echo "[demo-package] missing client build — make desktop build && make launcher build" >&2; \
	    exit 1; \
	  fi; \
	bash "$(HERE)/scripts/lifecycle/package/demo.sh" \
	    --platform "$(DEMO_PLATFORM)" \
	    --bin "$$comp_bin" \
	    --out "$(DEMO_OUT)" \
	    $(if $(RELEASE_BASE),--release-base-url "$(RELEASE_BASE)",)

demo-run:
	@bash "$(HERE)/scripts/lifecycle/run/demo.sh" $(ARGS)

setup:
	@$(MAKE) qt
	@test -f data/assets/catalog-content.json || echo "[setup] put the CipSoft assets of a licensed install in data/assets/"
	@echo "[setup] done — make desktop build && make desktop run (launcher: make launcher build && make launcher run)"

qt:
	@bash "$(HERE)/tools/qt/install-qt.sh" \
		$(if $(filter 1 true yes on,$(WASM)),--wasm,)

tibia-dump-smoke:
	@bash "$(HERE)/scripts/ci/check-session-dump-smoke.sh"

tibia-android:
	@bash "$(HERE)/scripts/lifecycle/build/android.sh" $(ARGS)

tibia-ios:
	@bash "$(HERE)/scripts/lifecycle/build/ios.sh" $(ARGS)
