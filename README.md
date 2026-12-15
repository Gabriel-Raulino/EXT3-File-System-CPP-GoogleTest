# 💾 EXT3 File System Simulator (C++17, GoogleTest)

<details open>
<summary><b>🇺🇸 Read in English</b></summary>

Academic project developed for the **Operating Systems Architecture** course (Computer Engineering, UFSC). A binary-disk **EXT3-style file system simulator** implemented in **C++17** (`fs.cpp`) against a fixed on-disk specification and verified with a 12-case **GoogleTest** suite that validates every resulting binary disk image **byte for byte** (with zero memory leaks verified under AddressSanitizer/LeakSanitizer & Valgrind).

### 📂 Project Structure

```
.
├── fs.cpp                       # EXT3 simulator implementation — initFs, addFile, addDir, remove, move (original work, 697 lines)
├── fs.h                         # Public API & 22-byte INODE struct definition (course-provided)
├── main.cpp                     # GoogleTest suite — 12 byte-exact tests covering all operations (course-provided)
├── sha256.cpp                   # OpenSSL EVP SHA-256 hash & hex-dump test helpers (course-provided)
├── sha256.h                     # Header for sha256.cpp (course-provided)
├── CMakeLists.txt               # CMake build config (uses system OpenSSL; finds or fetches GoogleTest automatically)
├── fs-case4.bin … fs-case12.bin # Pre-initialized binary disk fixtures used by tests 4–12 (course-provided)
├── images/                      # On-disk format, hex dump & bitmap diagrams from the course specification
├── .gitignore
└── README.md
```

> 💡 Per the assignment specification (*"only `fs.cpp` may be modified"*), `fs.cpp` is the original implementation; `fs.h`, `main.cpp`, `sha256.*`, and the `fs-case*.bin` fixtures are the course-provided interface and verification harness kept here so the test suite compiles and runs out of the box.

### 🚀 How to Run

**1. Prerequisites**

- **GNU GCC (`g++`)** with C++17 support (tested on GCC 15.2)
- **OpenSSL development headers** (`libssl-dev` on Debian/Ubuntu)
- **CMake ≥ 3.14** (automatically uses system GoogleTest if installed, or fetches GoogleTest v1.14.0 via `FetchContent` on first build) — **or** `libgtest-dev` if compiling directly with `g++`

**2. Build (CMake — recommended)**

```bash
mkdir build && cd build
cmake ..
cmake --build .
```

**Alternative: direct compilation with `g++`** (when `libgtest-dev` is installed locally):

```bash
g++ -std=c++17 fs.cpp main.cpp sha256.cpp -o main -lgtest -lcrypto -lpthread
```

**3. Run the test suite**

Run from the repository root so the tests can locate the `fs-case*.bin` fixtures:

```bash
cd ..
./main
```

All 12 tests should pass:

```text
[==========] Running 12 tests from 1 test suite.
...
[  PASSED  ] 12 tests.
```

*(Running `./main` creates temporary `*.solucao` output images in the working directory, already ignored in `.gitignore`. You can also verify memory safety with `valgrind --leak-check=full ./main`.)*

### 🎮 How It Works

**On-Disk Binary Layout.** The entire simulated file system lives inside a single binary file laid out contiguously from byte `0`:

<table>
<tr><td><img src="images/filesystem-layout.png" alt="On-disk binary layout of the simulated EXT3 file system"></td></tr>
<tr><td align="center"><i>On-disk binary layout specification — contiguous byte sequence from the 3-byte header (<code>T</code> = block size, <code>N</code> = number of blocks, <code>I</code> = number of inodes) through bitmap, inode array, root index, and data blocks.</i></td></tr>
</table>

- **Free-Block Bitmap:** each bit represents one data block (`0` = free, `1` = allocated), packed **LSB-first** inside each byte (`{ b7 b6 b5 b4 b3 b2 b1 b0, b15 … b8, … }`). Allocation performs a first-fit scan starting from block `0`.
- **Inode Structure (`22` bytes total):**
  ```cpp
  typedef struct {
      unsigned char IS_USED;                  // 0x01 = allocated, 0x00 = free
      unsigned char IS_DIR;                   // 0x01 = directory, 0x00 = regular file
      char NAME[10];                          // null-terminated entry name
      char SIZE;                              // file size in bytes, or direct child count for directories
      unsigned char DIRECT_BLOCKS[3];         // indices of up to 3 direct data blocks
      unsigned char INDIRECT_BLOCKS[3];       // reserved in on-disk struct layout
      unsigned char DOUBLE_INDIRECT_BLOCKS[3];// reserved in on-disk struct layout
  } INODE;
  ```
- **Directories:** every newly created directory (including root `/` at inode `0`, block `0`) immediately reserves one empty data block even while `SIZE = 0`. A directory's data block(s) store the 1-byte inode indices of its direct children sequentially, and `INODE.SIZE` tracks the count of direct children (not grandchildren).

<table>
<tr><td><img src="images/hex-dump-example.png" alt="Annotated hex dump of an initialized EXT3 disk image (fs-case4.bin)"></td></tr>
<tr><td align="center"><i>Annotated hex dump of an initialized image (<code>T = 2</code>, <code>N = 8</code>, <code>I = 6</code>, bitmap <code>0x01</code>) highlighting the 6 inodes (22 B each), root index (<code>0x00</code>), and 8 data blocks (2 B each).</i></td></tr>
</table>

<table>
<tr><td><img src="images/bitmap-mapping.png" alt="LSB-first bitmap-to-block mapping in a populated EXT3 disk image"></td></tr>
<tr><td align="center"><i>LSB-first bitmap mapping on a populated image (<code>/teste.txt = "abc"</code>, <code>/dec7556/t2.txt = "fghi"</code>) — bitmap byte <code>0x3F</code> (<code>0011 1111</code>) marks blocks <code>0–5</code> as allocated (red) and blocks <code>6–7</code> as free (blue).</i></td></tr>
</table>

**Implemented Operations (`fs.cpp`):**

- **`initFs(fsFileName, blockSize, numBlocks, numInodes)`:** creates and formats a fresh binary disk image, initializes the bitmap with `0x01` (reserving block `0` for `/`), creates root inode `0` (`IS_USED = 1`, `IS_DIR = 1`, `NAME = "/"`), sets root index to `0x00`, and zero-fills all data blocks.
- **`addFile(fsFileName, filePath, fileContent)`:** resolves the parent directory, allocates the first free inode and `ceil(len / blockSize)` free data blocks in the bitmap, writes the file payload across its `DIRECT_BLOCKS`, and appends the new inode index into the parent directory (allocating a new direct block for the parent if its current block is full).
- **`addDir(fsFileName, dirPath)`:** allocates the first free inode (`IS_DIR = 1`, `SIZE = 0`), pre-allocates one empty data block in the bitmap, and registers the new directory inside its parent's block list.
- **`remove(fsFileName, path)`:** follows real EXT3 **lazy-deletion** semantics required by the specification — sets `IS_USED = 0x00` and frees the target's blocks in the bitmap **without wiping the old inode fields or data block payload** (leaving residual bytes on disk). In the parent directory, remaining child inode indices are **left-shifted** to keep entries contiguous, `parent.SIZE` is decremented, and any trailing directory block that becomes empty is released back to the bitmap.
- **`move(fsFileName, oldPath, newPath)`:** rewrites `INODE.NAME` in place; if the parent directory changes (`P → P'`), detaches the inode from `P` (with left-shift compaction and trailing-block deallocation if applicable) and appends it to `P'` (allocating a new block if `P'` is full), without copying or relocating the file's data blocks.

### 🧪 Test Coverage

`main.cpp` (provided by the course) validates 12 scenarios by comparing the full resulting disk image byte for byte via `bytes_to_hex_stream`:

| Test | Operation | What it verifies |
|---|---|---|
| `init021005` | `initFs(..., 2, 10, 5)` | Format disk: 10 blocks × 2 B (2-byte bitmap `0x01 0x00`), 5 inodes, root `/` |
| `init011010` | `initFs(..., 1, 10, 10)` | Format disk: 10 blocks × 1 B, 10 inodes |
| `case3` | `initFs(..., 4, 32, 16)` | Format disk: 32 blocks × 4 B (4-byte bitmap), 16 inodes |
| `case4` | `addFile("/teste.txt", "abc")` | Multi-block file allocation in root (`2` blocks, bitmap `0x01 → 0x07`, root `SIZE` `0 → 1`) |
| `case5` | `addDir("/dec7556")` | Subdirectory creation with pre-allocated empty block (`bitmap` `0x07 → 0x0F`, root `SIZE` `1 → 2`) |
| `case6` | `addFile("/dec7556/t2.txt", "fghi")` | File creation inside a subdirectory (`2` blocks allocated, `bitmap` `0x0F → 0x3F`) |
| `case7` | `remove("/dec7556/t2.txt")` | Lazy file deletion inside subdirectory (`IS_USED = 0`, bitmap `0x3F → 0x0F`, residual data preserved) |
| `case8` | `remove("/dec7556")` | Empty subdirectory removal from root (frees reserved block `3`, bitmap `0x0F → 0x07`) |
| `case9` | `move("/dec7556/t2.txt", "/t2.txt")` | Cross-directory move into full root block, triggering dynamic 2nd block allocation for `/` (`bitmap` `0x3F → 0x7F`) |
| `case10` | `move("/teste.txt", "/dec7556/teste.txt")` | Cross-directory move out of root with left-shift compaction in `/` and append into `/dec7556` |
| `case11` | `remove("/a.txt")` | Removing the first of two root children — verifies left-shift compaction (`[01, 02] → [02, 02]`, `SIZE = 1`) and bitmap release |
| `case12` | `move("/b.txt", "/a.txt")` | In-place rename within the same directory (updates `INODE.NAME` only, bitmap & blocks untouched) |

### ⚠️ Note

- **Compiler requirement:** as requested by the course specification (GNU GCC + POSIX), `fs.cpp` uses stack-allocated Variable-Length Arrays (VLAs), which are a standard GCC/Clang C++ extension (not supported on MSVC).
- **Addressing scope:** `INDIRECT_BLOCKS[3]` and `DOUBLE_INDIRECT_BLOCKS[3]` are part of the fixed 22-byte `INODE` binary format, while the implemented operations and all 12 test cases operate over direct blocks (`DIRECT_BLOCKS[3]`) and one-level subdirectories beneath `/`.
- **CMake portability update:** `CMakeLists.txt` was updated from the original `VERSION 3.0.0` / `pkg-config` script to CMake `3.14+` with an automatic GoogleTest `FetchContent` fallback so the project builds cleanly on modern systems (including CMake 4.x); all C++ source files and binary test fixtures remain untouched from the original submission.
- **Specification figures:** the layout and hex-dump diagrams under `images/` are adapted from the course assignment specification slides for clarity.

---

**Developed by:** Gabriel Raulino Dal Pont

</details>

<details>
<summary><b>🇧🇷 Ler em Português (BR)</b></summary>

Trabalho final desenvolvido para a disciplina de **Arquitetura de Sistemas Operacionais** (Engenharia de Computação, UFSC). Um simulador de sistema de arquivos em disco binário baseado no padrão **EXT3**, implementado em **C++17** (`fs.cpp`) sobre uma especificação binária fixa e validado por uma suíte de 12 testes unitários em **GoogleTest** que verifica cada imagem binária gerada **byte a byte** (sem vazamentos de memória sob AddressSanitizer/LeakSanitizer e Valgrind).

### 📂 Estrutura do Projeto

```
.
├── fs.cpp                       # Implementação do simulador EXT3 — initFs, addFile, addDir, remove, move (autoria original, 697 linhas)
├── fs.h                         # Interface pública e definição da struct INODE de 22 bytes (fornecido na disciplina)
├── main.cpp                     # Suíte GoogleTest — 12 testes byte a byte cobrindo todas as operações (fornecido)
├── sha256.cpp                   # Utilitários de hash SHA-256 (OpenSSL EVP) e dump hexadecimal (fornecido)
├── sha256.h                     # Cabeçalho de sha256.cpp (fornecido)
├── CMakeLists.txt               # Configuração de build via CMake (OpenSSL do sistema + busca/download automático do GoogleTest)
├── fs-case4.bin … fs-case12.bin # Imagens binárias de disco pré-inicializadas usadas nos testes 4 a 12 (fornecidos)
├── images/                      # Diagramas de layout binário, dump hexadecimal e mapa de bits da especificação
├── .gitignore
└── README.md
```

> 💡 Conforme o enunciado do trabalho (*"você pode modificar somente o arquivo `fs.cpp`"*), `fs.cpp` é a implementação autoral; `fs.h`, `main.cpp`, `sha256.*` e os arquivos `fs-case*.bin` são a interface e o arcabouço de testes fornecidos pela disciplina, mantidos aqui para que o projeto compile e execute os testes diretamente.

### 🚀 Como Executar

**1. Pré-requisitos**

- **GNU GCC (`g++`)** com suporte a C++17 (testado no GCC 15.2)
- **Headers de desenvolvimento do OpenSSL** (`libssl-dev` em Debian/Ubuntu)
- **CMake ≥ 3.14** (usa o GoogleTest instalado no sistema se disponível, ou baixa o GoogleTest v1.14.0 automaticamente via `FetchContent` na primeira compilação) — **ou** `libgtest-dev` para compilação direta com `g++`

**2. Compilar (CMake — recomendado)**

```bash
mkdir build && cd build
cmake ..
cmake --build .
```

**Alternativa: compilação direta com `g++`** (quando `libgtest-dev` já está instalado):

```bash
g++ -std=c++17 fs.cpp main.cpp sha256.cpp -o main -lgtest -lcrypto -lpthread
```

**3. Executar a suíte de testes**

Execute a partir da raiz do repositório para que os testes encontrem os arquivos `fs-case*.bin`:

```bash
cd ..
./main
```

Todos os 12 testes devem passar:

```text
[==========] Running 12 tests from 1 test suite.
...
[  PASSED  ] 12 tests.
```

*(A execução de `./main` gera arquivos temporários `*.solucao` na pasta atual, já ignorados pelo `.gitignore`. Também é possível verificar ausência de vazamentos com `valgrind --leak-check=full ./main`.)*

### 🎮 Como Funciona

**Layout Binário em Disco.** Todo o sistema de arquivos simulado reside em um único arquivo binário contínuo a partir do byte `0`:

<table>
<tr><td><img src="images/filesystem-layout.png" alt="Layout binário em disco do sistema de arquivos EXT3 simulado"></td></tr>
<tr><td align="center"><i>Especificação do layout binário em disco — sequência contínua a partir do cabeçalho de 3 bytes (<code>T</code> = tamanho do bloco, <code>N</code> = número de blocos, <code>I</code> = número de inodes), mapa de bits, vetor de inodes, índice da raiz e vetor de blocos.</i></td></tr>
</table>

- **Mapa de Bits (Bitmap):** cada bit indica o estado de um bloco (`0` = livre, `1` = ocupado), organizado **LSB-first** em cada byte (`{ b7 b6 b5 b4 b3 b2 b1 b0, b15 … b8, … }`). A alocação percorre linearmente a partir do índice `0` (*first-fit*).
- **Estrutura `INODE` (`22` bytes no total):**
  ```cpp
  typedef struct {
      unsigned char IS_USED;                  // 0x01 = ocupado, 0x00 = livre
      unsigned char IS_DIR;                   // 0x01 = diretório, 0x00 = arquivo comum
      char NAME[10];                          // nome do arquivo/diretório (terminado em '\0')
      char SIZE;                              // tamanho em bytes (arquivo) ou nº de filhos diretos (diretório)
      unsigned char DIRECT_BLOCKS[3];         // índices de até 3 blocos diretos
      unsigned char INDIRECT_BLOCKS[3];       // reservado no layout binário da struct
      unsigned char DOUBLE_INDIRECT_BLOCKS[3];// reservado no layout binário da struct
  } INODE;
  ```
- **Diretórios:** todo diretório recém-criado (incluindo a raiz `/` no inode `0`, bloco `0`) já reserva um bloco vazio mesmo com `SIZE = 0`. Os blocos de um diretório armazenam sequencialmente os índices de 1 byte dos inodes filhos, e `INODE.SIZE` contabiliza apenas filhos diretos (não netos).

<table>
<tr><td><img src="images/hex-dump-example.png" alt="Dump hexadecimal anotado de uma imagem EXT3 inicializada (fs-case4.bin)"></td></tr>
<tr><td align="center"><i>Dump hexadecimal anotado de uma imagem recém-inicializada (<code>T = 2</code>, <code>N = 8</code>, <code>I = 6</code>, bitmap <code>0x01</code>), destacando os 6 inodes (22 B cada), o índice da raiz (<code>0x00</code>) e os 8 blocos de dados (2 B cada).</i></td></tr>
</table>

<table>
<tr><td><img src="images/bitmap-mapping.png" alt="Mapeamento LSB-first do mapa de bits para os blocos de dados"></td></tr>
<tr><td align="center"><i>Mapeamento LSB-first em uma imagem populada (<code>/teste.txt = "abc"</code>, <code>/dec7556/t2.txt = "fghi"</code>) — o byte <code>0x3F</code> (<code>0011 1111</code>) indica os blocos <code>0–5</code> ocupados (vermelho) e os blocos <code>6–7</code> livres (azul).</i></td></tr>
</table>

**Operações Implementadas (`fs.cpp`):**

- **`initFs(fsFileName, blockSize, numBlocks, numInodes)`:** cria e formata um novo disco binário, inicializa o mapa de bits com `0x01` (bloco `0` reservado para `/`), inicializa o inode `0` como raiz (`IS_USED = 1`, `IS_DIR = 1`, `NAME = "/"`), grava o índice da raiz (`0x00`) e zera os blocos de dados.
- **`addFile(fsFileName, filePath, fileContent)`:** localiza o diretório pai, aloca o primeiro inode livre e `ceil(len / blockSize)` blocos livres no bitmap, grava o conteúdo nos `DIRECT_BLOCKS` e insere o índice do novo inode nos blocos do pai (alocando um novo bloco direto ao pai caso o atual esteja cheio).
- **`addDir(fsFileName, dirPath)`:** aloca o primeiro inode livre (`IS_DIR = 1`, `SIZE = 0`), pré-aloca um bloco vazio no bitmap e registra o diretório no diretório pai.
- **`remove(fsFileName, path)`:** segue a semântica de **deleção preguiçosa** do EXT3 prevista na especificação — marca apenas `IS_USED = 0x00` e libera os blocos no bitmap **sem apagar os demais campos do inode nem o conteúdo antigo dos blocos** (deixando o "lixo" em disco). No diretório pai, compacta a lista de filhos com deslocamento à esquerda (*shift-left*), decrementa `parent.SIZE` e libera no bitmap o último bloco do pai caso ele fique vazio.
- **`move(fsFileName, oldPath, newPath)`:** atualiza `INODE.NAME`; caso o diretório pai mude (`P → P'`), remove a entrada de `P` (com compactação à esquerda e eventual desalocação de bloco vazio) e adiciona em `P'` (alocando novo bloco se necessário), sem mover os blocos de dados do arquivo.

### 🧪 Cobertura de Testes

`main.cpp` (fornecido pela disciplina) verifica 12 cenários comparando byte a byte toda a imagem binária resultante via `bytes_to_hex_stream`:

| Teste | Operação | O que valida |
|---|---|---|
| `init021005` | `initFs(..., 2, 10, 5)` | Formatação: 10 blocos × 2 B (bitmap de 2 bytes `0x01 0x00`), 5 inodes e raiz `/` |
| `init011010` | `initFs(..., 1, 10, 10)` | Formatação: 10 blocos × 1 B e 10 inodes |
| `case3` | `initFs(..., 4, 32, 16)` | Formatação: 32 blocos × 4 B (bitmap de 4 bytes) e 16 inodes |
| `case4` | `addFile("/teste.txt", "abc")` | Arquivo multi-bloco na raiz (`2` blocos, bitmap `0x01 → 0x07`, `SIZE` de `/` `0 → 1`) |
| `case5` | `addDir("/dec7556")` | Criação de subdiretório com pré-alocação de bloco vazio (`bitmap` `0x07 → 0x0F`, `SIZE` de `/` `1 → 2`) |
| `case6` | `addFile("/dec7556/t2.txt", "fghi")` | Criação de arquivo dentro de subdiretório (`2` blocos alocados, `bitmap` `0x0F → 0x3F`) |
| `case7` | `remove("/dec7556/t2.txt")` | Remoção preguiçosa em subdiretório (`IS_USED = 0`, bitmap `0x3F → 0x0F`, dados residuais mantidos) |
| `case8` | `remove("/dec7556")` | Remoção de subdiretório vazio da raiz (libera bloco `3`, bitmap `0x0F → 0x07`) |
| `case9` | `move("/dec7556/t2.txt", "/t2.txt")` | Movimentação para raiz com bloco cheio, disparando alocação do 2º bloco direto de `/` (`bitmap` `0x3F → 0x7F`) |
| `case10` | `move("/teste.txt", "/dec7556/teste.txt")` | Movimentação saindo da raiz com compactação à esquerda em `/` e inserção em `/dec7556` |
| `case11` | `remove("/a.txt")` | Remoção do primeiro de dois filhos da raiz — valida compactação (`[01, 02] → [02, 02]`, `SIZE = 1`) e liberação no bitmap |
| `case12` | `move("/b.txt", "/a.txt")` | Renomeação no mesmo diretório (altera apenas `INODE.NAME`, preservando bitmap e blocos) |

### ⚠️ Observação

- **Compilador:** seguindo o enunciado da disciplina (GNU GCC + POSIX), `fs.cpp` utiliza *Variable-Length Arrays* (VLAs) na pilha, extensão suportada por GCC/Clang (não suportada pelo MSVC).
- **Escopo de endereçamento:** `INDIRECT_BLOCKS[3]` e `DOUBLE_INDIRECT_BLOCKS[3]` fazem parte do layout fixo de 22 bytes da struct `INODE`, enquanto a implementação e os 12 casos de teste cobrem endereçamento por blocos diretos (`DIRECT_BLOCKS[3]`) e subdiretórios de um nível sob `/`.
- **Atualização do CMake:** o `CMakeLists.txt` foi atualizado em relação ao original (`VERSION 3.0.0` / `pkg-config`) para CMake `3.14+` com fallback automático via `FetchContent` do GoogleTest, garantindo compilação limpa em ambientes atuais (incluindo CMake 4.x); todos os fontes C++ e arquivos binários de teste permanecem idênticos à entrega original.
- **Figuras da especificação:** os diagramas de layout e dump hexadecimal em `images/` foram extraídos dos slides de especificação da disciplina para ilustrar visualmente o formato binário.

---

**Desenvolvido por:** Gabriel Raulino Dal Pont

</details>
