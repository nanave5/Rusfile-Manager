# Rusfile Manager — v0.1.0 (protótipo)

Explorador de arquivos desktop escrito do zero em Rust, usando diretamente Win32, GDI, Common Controls e funções Shell do Windows via FFI. Nenhum código do WFM ou Thunar foi incorporado. A interface inicial tem aparência clássica do Windows, com layout inspirado no Thunar. Não usa crates externos, Electron, GTK, Qt, WebView ou um renderizador 3D.

## Recursos implementados no código

- Barra lateral de pastas pessoais e unidades disponíveis (C:, D:, Z: etc., quando mapeadas).
- Abas independentes, histórico de navegação, subir pasta e caminho editável.
- Visualizações de ícones e detalhes (nome, tipo, tamanho); ícones do sistema.
- Abrir pastas e arquivos associados, inclusive EXE via ShellExecute.
- Copiar, recortar, colar (área de transferência interna), excluir, renomear e criar pasta.
- Menu de contexto, atalhos de teclado e exibição de arquivos ocultos.
- Leitura de diretórios e operações Shell em threads separadas; a apresentação da lista é feita na thread da interface.

Não há ainda pesquisa, extração de arquivos, temas próprios claro/escuro, drag-and-drop, favoritos editáveis, integração com clipboard do Windows ou suporte touch dedicado. A interface aceita eventos de mouse que o Wine ou o Android gerarem. A exclusão solicita confirmação; a lixeira depende do ambiente e pode não estar disponível.

## Compilação pelo GitHub Actions

1. Extraia o ZIP e envie o conteúdo da pasta do projeto para a raiz do seu repositório GitHub (incluindo `.github` e `.cargo`).
2. Abra **Actions > Build Windows EXE > Run workflow** (ou faça push para `main`).
3. Após a compilação bem-sucedida, baixe o artefato `RusfileManager-x64` ou `RusfileManager-x86`.
4. Extraia o artefato e abra o `.exe` no Windows ou dentro do Wine/Winlator.

Cada arquitetura gera um único executável. O CRT é configurado para link estático com MSVC. O programa ainda utiliza DLLs do sistema Windows/Wine (user32, kernel32, gdi32, comctl32, shell32, ole32 etc.). Não deve exigir bibliotecas próprias ao lado do EXE. A lista de imports e a execução ainda precisam ser verificadas após a primeira compilação.

## Compilação local no Windows

Instale o Rust com rustup e Visual Studio Build Tools com o componente Desktop development with C++.

```powershell
rustup target add x86_64-pc-windows-msvc i686-pc-windows-msvc
cargo build --release --locked --target x86_64-pc-windows-msvc
cargo build --release --locked --target i686-pc-windows-msvc
```

O binário fica em `target/<target>/release/rusfile-manager.exe`.

## Atalhos

- Enter: abrir seleção / navegar pelo endereço
- Ctrl+L: barra de endereço
- Alt+Esquerda/Direita: voltar/avançar
- Alt+Cima ou Backspace: pasta superior
- Ctrl+T / Ctrl+W: abrir/fechar aba
- Ctrl+C / Ctrl+X / Ctrl+V: copiar/recortar/colar dentro do app
- F2: renomear
- F5: atualizar
- Delete: excluir, com confirmação

## Validação pendente

O ambiente em que este código foi criado não possui toolchain Rust ou Wine e não permite baixar o compilador. O código foi revisado estaticamente, mas **não foi compilado nem executado**. O GitHub Actions é a primeira validação real. Antes de usar com arquivos importantes, teste criação de pasta, renomear, copiar/mover e exclusão em um diretório descartável; teste caminhos Unicode, grandes diretórios, abas e as unidades C:/D:/Z: no Wine. Não há medições de RAM, FPS ou tempo de abertura.
