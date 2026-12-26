#!/bin/bash
# Instalador do Master Sample: monta o plugin neste Mac e coloca nas pastas certas.
set -euo pipefail
cd "$(dirname "$0")"
OBRA="$HOME/Library/Caches/MasterSample"
LOG="$OBRA/instalacao.log"
CMAKE_NOME="cmake-3.31.6-macos10.10-universal"
CMAKE_SHA="dc49fe67e0841e1d21b9e694d4858bbc06118165be5ebd8da0f2028216d56e6c"
JUCE_VERSAO="8.0.15"

falhou() { echo; echo "Não deu certo: $1"; [ -f "$LOG" ] && echo "Me mande este arquivo: $LOG"; exit 1; }

[ "$(uname)" = "Darwin" ] || { echo "Este instalador é para Mac."; exit 1; }
mkdir -p "$OBRA"
: > "$LOG"
echo "Master Sample"
echo

if ! xcode-select -p >/dev/null 2>&1; then
  echo "Falta o pacote de ferramentas da Apple (gratuito)."
  echo "Uma janela vai abrir: clique em Instalar, espere terminar e rode este instalador de novo."
  xcode-select --install || true
  exit 0
fi

echo "1 de 4  Baixando o que falta"
if [ ! -x "$OBRA/$CMAKE_NOME/CMake.app/Contents/bin/cmake" ]; then
  curl -fL --retry 3 -o "$OBRA/cmake.tgz" "https://github.com/Kitware/CMake/releases/download/v3.31.6/$CMAKE_NOME.tar.gz" >>"$LOG" 2>&1 || falhou "o download do CMake falhou. Confira a internet."
  echo "$CMAKE_SHA  $OBRA/cmake.tgz" | shasum -a 256 -c - >>"$LOG" 2>&1 || falhou "o CMake baixado veio diferente do esperado."
  tar xzf "$OBRA/cmake.tgz" -C "$OBRA"
  rm "$OBRA/cmake.tgz"
fi
CMAKE="$OBRA/$CMAKE_NOME/CMake.app/Contents/bin/cmake"
JUCE="$OBRA/JUCE-$JUCE_VERSAO"
if [ ! -f "$JUCE/CMakeLists.txt" ]; then
  rm -rf "$JUCE"
  git clone --depth 1 -b "$JUCE_VERSAO" https://github.com/juce-framework/JUCE "$JUCE" >>"$LOG" 2>&1 || falhou "o download do JUCE falhou. Confira a internet."
fi

echo "2 de 4  Preparando"
# Trabalha numa cópia, em caminho sem espaços nem acentos
rm -rf "$OBRA/fonte" "$OBRA/obra"
mkdir -p "$OBRA/fonte"
cp -R CMakeLists.txt Source assets libs "$OBRA/fonte/" || falhou "a pasta do instalador está incompleta. Descompacte o zip de novo."
ARCH="x86_64"
[ "$(sysctl -n hw.optional.arm64 2>/dev/null || echo 0)" = "1" ] && ARCH="arm64"
"$CMAKE" -S "$OBRA/fonte" -B "$OBRA/obra" -DCMAKE_BUILD_TYPE=Release -DJUCE_DIR="$JUCE" -DCMAKE_OSX_ARCHITECTURES="$ARCH" >>"$LOG" 2>&1 || falhou "a preparação parou."

echo "3 de 4  Montando o plugin (leva alguns minutos, o Mac pode esquentar)"
"$CMAKE" --build "$OBRA/obra" --config Release -j "$(sysctl -n hw.ncpu)" >>"$LOG" 2>&1 || falhou "a montagem parou."

echo "4 de 4  Instalando"
SAIDA="$OBRA/obra/MasterSample_artefacts/Release"
AU="$HOME/Library/Audio/Plug-Ins/Components"
VST="$HOME/Library/Audio/Plug-Ins/VST3"
APPS="$HOME/Applications"
mkdir -p "$AU" "$VST" "$APPS"
rm -rf "$AU/Master Sample.component" "$VST/Master Sample.vst3" "$APPS/Master Sample.app"
cp -R "$SAIDA/AU/Master Sample.component" "$AU/"
cp -R "$SAIDA/VST3/Master Sample.vst3" "$VST/"
cp -R "$SAIDA/Standalone/Master Sample.app" "$APPS/"
for p in "$AU/Master Sample.component" "$VST/Master Sample.vst3" "$APPS/Master Sample.app"; do
  codesign --force --deep --sign - "$p" >>"$LOG" 2>&1 || falhou "a assinatura local falhou."
done

killall -9 AudioComponentRegistrar >/dev/null 2>&1 || true
sleep 2
if auval -v aumu Msmp Hlws >>"$LOG" 2>&1; then
  echo
  echo "Pronto. O teste oficial da Apple para plugins passou."
else
  echo
  echo "Instalado, mas o teste da Apple (auval) reclamou, e o Logic pode recusar o plugin."
  echo "Me mande este arquivo: $LOG"
fi
echo "Feche e abra a DAW. No Logic: pista de instrumento, AU Instruments, Master, Master Sample."
