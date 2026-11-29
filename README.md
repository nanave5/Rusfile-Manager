# Rusfile Manager 0.2.0 — Qt Edition

Gerenciador de arquivos para Windows/Wine, inspirado no Thunar. Esta versão substitui os controles Win32/GDI da v0.1 por **Qt 6 Widgets (Fusion)**, com núcleo de operações e leitura de diretórios em Rust. Não usa Qt Quick, QML, Electron ou WebView.

## O que mudou

- Tema escuro por padrão e tema claro, com preferência persistida.
- Barra de ferramentas compacta, ícones vetoriais desenhados por QPainter e incorporados ao executável (sem pacotes de ícones externos).
- Barra lateral com pastas pessoais, favoritos padrão e unidades, incluindo C:, D:, F: e Z: quando disponíveis.
- Abas independentes, histórico por aba, barra de endereço, busca na pasta atual e navegação por teclado.
- Grade com ícones de 54 px e tabela de detalhes com ordenação, nome, tipo, tamanho e data.
- Operações Rust em threads: leitura, copiar, recortar, colar, renomear, criar pasta e excluir. Abre EXE com diretório de trabalho do programa.
- Área de transferência de arquivos Qt (cópia/recorte no próprio app); não sobrescreve arquivos no destino.
- Barra de estado com seleção e espaço livre. Arquivos ocultos podem ser habilitados por Ctrl+H.

O título e os botões de minimizar/maximizar/fechar continuam sob controle do gerenciador de janelas do Wine. Os controles virtuais do Winlator não fazem parte deste programa.

## Compilação no GitHub

O workflow `Rusfile Manager - Qt static EXE` compila QtBase estático a partir da fonte, testa o núcleo Rust, vincula Qt Widgets e o núcleo Rust no mesmo PE, verifica as dependências com dumpbin e abre uma janela de teste no Windows. Em seguida publica o artefato `RusfileManager-Qt-x64` contendo apenas `RusfileManager-x64.exe`.

A primeira compilação do Qt é substancialmente mais pesada que a v0.1. O cache guarda o Qt já compilado para as próximas execuções. Esta versão é x64; não oferece x86 pois Qt 6 não lista Windows x86 como plataforma oficialmente suportada. Mantenha a v0.1 para ambientes exclusivamente 32-bit.

Para aplicar o patch sobre a versão 0.1 original:

```sh
git apply --check Rusfile-Manager-Qt-v0.2.0.patch
git apply Rusfile-Manager-Qt-v0.2.0.patch
git add -A
git commit -m "Migrate Rusfile Manager UI to static Qt Widgets"
git push origin main
```

Ou substitua o conteúdo do repositório pelo ZIP completo, removendo `src/main.rs` e `src/win.rs` antigos. O workflow já está incluído.

## Compilação manual (Windows x64)

Requisitos: MSVC 2022 (C++ Desktop), Rust estável, CMake, Ninja, PowerShell. Em um Developer PowerShell x64:

```powershell
rustup target add x86_64-pc-windows-msvc
./scripts/build-qt.ps1 -Root C:/rusfile-qt-size
cargo test --locked --target x86_64-pc-windows-msvc
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:/rusfile-qt-size/install
cmake --build build --parallel 4
./scripts/check-exe.ps1 -Exe build/RusfileManager-x64.exe
```

A vinculação estática do Qt e CRT é exigida. A configuração rejeita Qt dinâmico. O plugin da plataforma Windows entra no próprio binário. O executável continuará precisando das DLLs normais do sistema Windows/Wine. Qt Widgets renderiza a interface com QPainter/raster, e Qt é compilado sem OpenGL. Não há garantia de compatibilidade com todas as versões do Wine até testar.

## Arquitetura

- `src/lib.rs`: núcleo Rust (UTF-16, listagem, atributos, operações, FFI e testes).
- `qt/main.cpp`: adaptador C++ para Qt Widgets e modelo de visualização, incluindo ícones e estilos. Qt é uma biblioteca C++; o frontend usa C++ para ligar diretamente a API oficial. Não é um aplicativo 100% Rust nesta edição.
- `qt/core.h`: contrato C ABI entre Rust e Qt.
- `CMakeLists.txt`: build Rust, link estático e importação de plugins Qt.
- `scripts/`: compilação de Qt estático e checagem do PE.

## Limitações e segurança

- Excluir é permanente nesta edição; pede confirmação. Não há lixeira. Copiar links simbólicos/junctions é recusado. Operações múltiplas param no primeiro erro; resultados parciais são mantidos e informados. Cópia não preserva todos os metadados NTFS, ACLs ou ADS. Não use para migração de arquivos críticos sem testar e fazer backup.
- Busca apenas no diretório exibido, sem indexador. Não há extração de arquivos compactados, favoritos editáveis ou miniaturas de imagens.
- As preferências criam um pequeno INI no perfil do usuário; nenhuma DLL de interface ou pacote de recursos deve acompanhar o EXE.
- Código-fonte e workflow preparados, mas ainda não compilados nem executados no ambiente de geração. O GitHub Actions e testes reais no Wine são necessários.

## Qt e distribuição

QtBase 6.11.3: https://download.qt.io/archive/qt/6.11/6.11.3/submodules/

O workflow gera artefatos de teste, não publica releases públicas automaticamente. Qt tem licenças LGPL/GPL/comerciais; antes de distribuir publicamente um EXE estático, escolha uma licença compatível e cumpra as obrigações aplicáveis (avisos, textos de licença, código correspondente do Qt e possibilidade de relink conforme a licença, ou licença comercial válida). O script de compilação não constitui um pacote de conformidade de distribuição. O licenciamento do código próprio deve ser decidido pelo proprietário do projeto.

Referência: https://www.qt.io/development/open-source-lgpl-obligations

### Correção da compilação (ICU)

O Qt é configurado com `-no-icu -no-feature-winsdkicu` para evitar também o ICU do Windows SDK. O cache e a pasta de compilação foram alterados para impedir a reutilização da versão anterior. O verificador de DLLs continua bloqueando ICU e runtimes externos. A inicialização no Windows e a compatibilidade com Wine devem ser verificadas na próxima compilação.

### Compatibilidade com unidades Wine (Z:)

A enumeração utiliza `GetLogicalDrives`, `FindFirstFileW` e `FindNextFileW` no Rust. Atributos, tamanho e data vêm da própria enumeração, sem reabrir cada arquivo. `GetFileAttributesW` distingue pasta vazia de falha quando necessário. Erros reais de enumeração são exibidos, mantendo itens já lidos. O Qt não bloqueia unidades por `QFileInfo::isDir()`; caminhos como `Z:` são normalizados para `Z:/`. O espaço livre usa `GetDiskFreeSpaceExW` em outra tarefa após exibir os itens. O histórico permite voltar de um caminho inacessível. As permissões e os mapeamentos do Wine continuam válidos.

Foram removidos somente os atalhos Downloads, Imagens, Vídeos e Músicas da barra lateral. As pastas reais continuam intactas. Foram adicionados testes Windows para listagem, pasta vazia, UTF-16, ocultos, raiz de unidade e espaço livre.

### Compilação otimizada para tamanho

- QtBase estático com `-optimize-size -ltcg`, sem ICU, SSL, SQL, PrintSupport ou DBus. Esses módulos opcionais não são usados pela interface; os módulos Widgets, Gui, Core e Concurrent e o suporte de fontes, texto Unicode e regex continuam disponíveis.
- O link inclui somente o plugin estático de plataforma Windows, sem plugins padrão adicionais. A interface usa Fusion e ícones desenhados pelo QPainter; não possui visualizador de imagens.
- Frontend MSVC com `/O1 /GL /Gy /Gw`, link `/LTCG /OPT:REF /OPT:ICF /INCREMENTAL:NO`. Rust usa `opt-level = "z"`, LTO, uma unidade de codegen e mantém unwind para proteger a fronteira FFI.
- Cache separado e identificado pela versão do MSVC e pelo hash do script Qt; use um diretório de build novo na compilação manual. O workflow continua verificando DLLs e inicialização e registra o tamanho em bytes e MiB no resumo do Actions.
- Sem UPX. Nenhum código de interface ou sistema de arquivos foi removido. A redução efetiva e a compatibilidade no Wine precisam ser verificadas após a compilação; módulos que já não entravam no link podem não afetar o tamanho final.


## Otimização de RAM

- `FileModel` (`QAbstractTableModel`) mantém um registro por entrada (nome, tamanho, data, flags), com prefixo de diretório compartilhado. Sem quatro `QStandardItem` por arquivo. Caminho, tipo, data, tamanho e ícones são produzidos sob demanda. O Rust entrega o nome direto do `WIN32_FIND_DATAW`, sem construir caminhos individuais durante a enumeração.
- Apenas uma visualização (grade ou detalhes) existe de cada vez. A seleção e a ordenação permanecem no modelo compartilhado; a grade organiza os itens em lotes de 128. O modelo ainda enumera o diretório inteiro para preservar pesquisa e ordenação globais; não há paginação de arquivos.
- Cancelamento cooperativo da enumeração entre chamadas Win32. Apenas uma leitura ativa e a navegação mais recente ficam pendentes; consultas de disco têm fila independente, também limitada à solicitação mais recente. Uma operação de arquivo pode executar em paralelo. Cada pool tem um worker e expira após 1 s ocioso. Uma chamada Win32 bloqueada não pode ser interrompida por esse mecanismo.
- Cache global `QPixmapCache` limitado a 2048 KiB (não é um limite para toda a memória gráfica), três tamanhos de pixmap por ícone, histórico limitado a 128 caminhos por aba, seleção por intervalos sem gerar todos os índices das células.
- Testes de enumeração/cancelamento Rust e `--model-test` (10.003 entradas sintéticas, filtros, ordenação, seleção, troca de visualização e limpeza). O CI executa o teste antes do smoke test existente. A configuração do Qt estático e o cache de build anterior foram preservados.

A redução real depende da pasta, do Wine e do tradutor de CPU; o custo base do Qt não foi eliminado. Compare a mesma pasta, tamanho da janela e modo de visualização, após alguns segundos ocioso, na mesma sessão do Wine. No Android, compare PSS (e, se disponível, USS) do mesmo conjunto de processos; não compare RSS de um processo com PSS de outro. Não há medição real de RAM incluída neste patch.


### Abas, barra lateral e XInput

- Botão × das abas desenhado pelo aplicativo, com ícone e cores dos temas claro e escuro. A última aba permanece aberta; seu botão fica desabilitado. Os rótulos RUSFILE / MANAGER e FAVORITOS foram removidos, sem remover os atalhos Início, Desktop ou Documentos. UNIDADES permanece.
- Controle XInput ativado por padrão, com opção persistente no menu Mais opções. O programa tenta carregar `xinput1_4.dll`, `xinput1_3.dll` ou `xinput9_1_0.dll` do diretório de sistema do Windows/Wine; não distribui DLLs extras. Sem essas APIs o app continua funcionando com mouse/teclado. O primeiro controle XInput detectado é utilizado.

| Controle | Ação |
|---|---|
| D-pad / analógico esquerdo | Navegar pela grade, lista ou barra lateral |
| A | Abrir item/pasta ou ativar opção de menu |
| B | Aba anterior ou fechar menu |
| X | Menu de contexto do item em foco |
| Y | Alternar entre arquivos e barra lateral |
| LB | Subir uma pasta |
| RB | Próxima aba |

- Repetição somente para direções, zona morta do analógico, proteção contra botão mantido durante troca de foco/reconexão. Polling de aproximadamente 30 Hz com controle conectado e janela ativa, 4 Hz quando desconectado ou em segundo plano (sem consultar XInput quando inativo); sem novo worker. Diálogos modais continuam usando mouse/teclado, inclusive confirmações de exclusão. A compatibilidade depende do Wine/Proton expor o controle como XInput; não converte DirectInput nem Android diretamente.
- O teste `--model-test` inclui verificações do estado dos botões de aba e da lógica de entrada. A lógica independente de Qt foi testada localmente em C++17; a compilação Windows e o funcionamento com um controle real ainda precisam ser testados.
