# God of War (2018) Daedalus Android

Port experimental de **God of War (2018) para Android ARM64**, mantido por [Erick Mendes · Daedalus Emulator](https://github.com/erickmendes22). O app prepara os arquivos da sua cópia de PS4 no aparelho, traduz o código x86-64 com FEX e renderiza em Vulkan.

[Versões publicadas](https://github.com/erickmendes22/God-of-War-2018-Daedalus-Android/releases) · [Compilações](https://github.com/erickmendes22/God-of-War-2018-Daedalus-Android/actions/workflows/launcher.yml) · [Relatar problema](https://github.com/erickmendes22/God-of-War-2018-Daedalus-Android/issues) · [Canal Daedalus Emulator](https://www.youtube.com/@daedalusemulator) · [English](README.en.md)

## [♥ Donate · Apoie a Daedalus](https://erickmendes22.github.io/Daedalus-Emulator/)

O apoio é voluntário e ajuda a testar mais aparelhos. A página seleciona Pix no Brasil e Wise no exterior. Você pode trocar o idioma e a forma de apoio.

## Como jogar · 0.1.0

1. Use um aparelho ARM64 com Android 11 ou superior e Vulkan. Instale um APK assinado. As builds internas de teste usam um certificado temporário.
2. Selecione a pasta completa da sua cópia de PS4 com `eboot.bin`, `sce_sys`, `sce_module` e os dados do jogo. Mantenha uma cópia dos seus saves.
3. Confira a região e a atualização. O launcher reconhece CUSA07408, CUSA07410, CUSA07411 e CUSA07412 com a versão 01.35. A CUSA07410 também aceita o executável compatível da 01.36. Os patches dependem do binário.
4. Comece em 720p e use a preparação offline antes de jogar. Ainda podem ocorrer travadas na primeira visita a uma área.

## Recursos

- Turnip R73 em Adreno compatível. Mali e Exynos usam o driver do sistema.
- Opções de resolução, GSR2, limite de FPS, patches gráficos e controles por toque.
- Rotação automática do launcher. O jogo permanece na horizontal.
- Exportação de diagnóstico na aba Arquivos. Ao abrir uma issue, informe aparelho, driver, versão do jogo e como reproduzir o problema. Mantenha arquivos do jogo, shaders e logs privados fora das issues públicas.

## Compilação

O [fluxo do launcher](.github/workflows/launcher.yml) confere os arquivos nativos e reutiliza o runtime da base assinada 0.1.0. O APK alinhado requer assinatura offline. Se a base expirar ou o código nativo mudar, atualize a referência com uma compilação nativa verificada.

## Créditos


- [Daedalus · GOW 2018](https://github.com/erickmendes22/gow3_android_daedalus_fork/tree/a787280a99171f16abb3cbfae5948749dcc64c6b) · [FEX-Emu](https://github.com/FEX-Emu/FEX) · [Mesa / Turnip](https://gitlab.freedesktop.org/mesa/mesa) · [Qualcomm GSR2](android-launcher/app/src/main/assets/licenses/Snapdragon-GSR2.txt).
- [illusion & TL431](https://github.com/illusionyy/PS-Game-Patch/blob/main/patches/xml/GodOfWar-Orbis.xml) — FPS, TAA, resolução.
- [vjt](https://github.com/vjt/shadPS4) — CUSA07410. [Bachata S4](https://github.com/JICA98/Bachata-S4) — GodOfWar2018.xml, CUSA07408.
- [TLOU Remastered](https://github.com/erickmendes22/tlou-remastered-android) · [Driveclub](https://github.com/erickmendes22/driveclub-recomp-Arm64-Aot-) · [GOW2018.md](GOW2018.md).

- **erickmendes22 / Daedalus Emulator** — manutenção desta fork e adaptações para Android.
- **[zFitness/gow3_android](https://github.com/zFitness/gow3_android)** — projeto Android usado como base.
- **[ducvd89/Bloodborne-Android](https://github.com/ducvd89/Bloodborne-Android)** — infraestrutura Android/Bionic adaptada para o carregamento de drivers Vulkan, apresentação por AHardwareBuffer, preparação nativa e compilação de dependências.
- **[FelipePrado0/gow3_pc](https://github.com/FelipePrado0/gow3_pc)** e **[R-V-L/gow3_pc](https://github.com/R-V-L/gow3_pc)** — projetos de origem e melhorias do port.
- **[deadinside28/bloodborne_pc](https://github.com/deadinside28/bloodborne_pc)** — projeto que fundamentou a cadeia de ports.
- **[cuesta4/shadPS4](https://github.com/cuesta4/shadPS4)** e **[equipe do shadPS4](https://github.com/shadps4-emu/shadPS4)** — renderizador e correções gráficas.
- **[fexdroid](https://github.com/cobrabm12/fexdroid)** — infraestrutura Android utilizada pelo projeto de origem.
- **kvicken, cuesta4 e illusion0001** — patches e trabalhos que deram origem às adaptações de resolução, texturas, vídeos e taxa de quadros.
- **[Alpish08/gow3_android_daedalus_fork](https://github.com/Alpish08/gow3_android_daedalus_fork)** — implementação de referência para uniform buffers (UBO) de leitura dos shaders, adaptada a partir do [commit 8290c9f](https://github.com/Alpish08/gow3_android_daedalus_fork/commit/8290c9faa91e6997439fa6e5592e87570cd0bce6).
- **[contatg/PistonPort-Android](https://github.com/contatg/PistonPort-Android)** — port de referência para melhorias de desempenho na Mali, especialmente indexação de shaders sob demanda e carregamento tardio de metadados de shaders compatíveis.
- **[JICA98/Bachata-S4](https://github.com/JICA98/Bachata-S4)** e **[zenithblue-oss/shadps4-arm64](https://github.com/zenithblue-oss/shadps4-arm64)** — referências de compatibilidade Mali/PanVK, incluindo alternativas de descriptor sets, operações de imagem e gerenciamento de recursos dos shaders.
- **StevenMXZ, WinNative-Emu e colaboradores do Mesa/Turnip** — drivers integrados e respectivas correções.

Mais atribuições estão nos [avisos do runtime Bionic](tools/android/bionic/NOTICE.txt) e nas licenças dos componentes utilizados.

## Licença

**GNU GPL v2 ou posterior.** Consulte [LICENSE](LICENSE). Os componentes de terceiros mantêm suas respectivas licenças.

Nenhum arquivo do jogo é distribuído. Este projeto não é afiliado à Sony Interactive Entertainment ou ao Santa Monica Studio.
