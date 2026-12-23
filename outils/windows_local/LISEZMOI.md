# Fabriquer PROTEON.exe sans GitHub Actions (depuis Linux)

Utilise quand GitHub Actions n'est pas disponible. Teste avec Ubuntu 24.04 et MinGW-w64 11.

1. `apt install g++-mingw-w64-x86-64-posix mingw-w64-tools libwine-dev ninja-build cmake`
2. Cloner JUCE `8.0.17-security`, puis `grep -rlIZ $'\r' modules | xargs -0 sed -i 's/\r$//'` et `patch -p1 < juce-8.0.17-mingw.patch`.
3. Copier `d2d1_2.h d2d1_3.h d2d1effects_1.h d2d1effects_2.h` de `/usr/include/wine/wine/windows` dans un dossier ENTETES.
4. Configurer :

```
cmake -S . -B win -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=outils/windows_local/mingw.cmake \
  -DPROTEON_JUCE_DIR=JUCE \
  -DCMAKE_CXX_FLAGS="-D_WIN32_WINNT=0x0A00 -DWINVER=0x0A00 -DNTDDI_VERSION=0x0A00000B -Wa,-mbig-obj -isystem ENTETES -include cstring -include intrin.h" \
  -DCMAKE_EXE_LINKER_FLAGS="-static -static-libgcc -static-libstdc++ -Wl,--stack,8388608" \
  -DCMAKE_CXX_STANDARD_LIBRARIES="-Wl,--start-group -lwinmm -lksuser -lole32 -loleaut32 -luuid -lcomdlg32 -lws2_32 -lwininet -lversion -lshlwapi -lshell32 -limm32 -lrpcrt4 -ldxgi -ld2d1 -ldwrite -ld3d11 -ldcomp -lwinspool -lgdi32 -luser32 -ladvapi32 -lcomctl32 -ldbghelp -lshcore -lavrt -lmfuuid -lwbemuuid -ldxguid -lpropsys -ldwmapi -luxtheme -Wl,--end-group"
ninja -C win PROTEON_Standalone proteon_tests
```

Cette version utilise l'affichage logiciel de JUCE. Le chemin normal reste `.github/workflows/windows.yml` (lancement manuel).
