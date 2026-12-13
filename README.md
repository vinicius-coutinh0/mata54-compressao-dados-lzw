# Trabalho Prático — Compressão de Dados com Algoritmo LZW

**Disciplina:** MATA54 — Algoritmos e Estruturas de Dados II (2026.2)  
**Instituição:** Universidade Federal da Bahia (UFBA) — Instituto de Computação (IC) — Departamento de Ciência da Computação (DCC)  
**Professor:** George Lima  

## Integrantes da Equipe
* **Priscila Araújo** — Matrícula: `221215968`
* **Vinicius Coutinho** — Matrícula: `221215966`
* **Rafael Garrido** — Matrícula: `222115786`

---

## 1. Instruções de Compilação e Execução

O projeto foi desenvolvido em **C++17** fazendo uso exclusivo da biblioteca padrão da linguagem, sem bibliotecas externas ou módulos de compressão prontos, compatível com `g++ 13` no ambiente **Ubuntu 24.04 LTS**.

### Compilação e Testes
Na raiz do projeto, execute:

```bash
# Compilar e gerar o executável ./lzw_tool na raiz do projeto
make

# Executar a suíte automatizada de testes de integridade e casos de borda
make test

# Remover objetos (.o), dependências (.d) e o binário gerado
make clean
```

### Sintaxe de Execução

```bash
./lzw_tool [--debug] <MODO> <arquivo_entrada> <arquivo_saida>
```

Exemplos de uso:

```bash
# Compressão silenciosa
./lzw_tool --com dados.txt dados.lzw

# Descompressão silenciosa
./lzw_tool --desc dados.lzw dados_restaurado.txt

# Compressão e descompressão com rastreamento passo a passo
./lzw_tool --debug --com teste.txt teste.lzw
./lzw_tool --debug --desc teste.lzw teste_restaurado.txt
```

Quando `--debug` é passado antes do `<MODO>`, o programa executa a operação normalmente e imprime na saída padrão (`stdout`) o rastro passo a passo contendo o número do passo, a cadeia avaliada, o código emitido ou lido, as novas entradas inseridas no formato `índice=(prefixo, sufixo)` e os eventos de reinicialização por dicionário cheio. Em caso de parâmetros inválidos, arquivo inexistente ou arquivo comprimido malformado, uma mensagem explicativa é exibida em `stderr` e o programa encerra com código de retorno `1`. Quando a saída é um arquivo regular (ou ainda não existe), uma falha não deixa conteúdo parcial no destino; links simbólicos e destinos especiais são gravados diretamente, e a interrupção do processo pode deixar o temporário `<saida>.tmp`. Usar o mesmo arquivo como entrada e saída é recusado.

---

## 2. Versão Implementada e Largura dos Códigos

Foi implementada a **versão de largura fixa de 12 bits**, permitindo endereçar um dicionário de até $M = 2^{12} = 4096$ entradas:

* **Índices `0` a `255`:** alfabeto inicial pré-populado com todos os possíveis valores de 1 byte ($|\Sigma| = 256$).
* **Índices `256` a `4095`:** cadeias aprendidas dinamicamente durante a execução (até $3840$ novas entradas por ciclo).

---

## 3. Estruturas de Dados Utilizadas e Justificativa

### 3.1 Codificador (Compressão): Tabela Hash com Endereçamento Aberto
* **Estrutura:** `EncoderDictionary` (`src/dictionary.hpp`), implementada como uma Tabela Hash própria com endereçamento aberto e sondagem linear (*Linear Probing*).
* **Identificação das entradas:** Cada entrada é indexada exclusivamente pelo par `(código_do_prefixo, byte_sufixo)`, compactado em um inteiro sem sinal de 32 bits pela operação `(prefix << 8) | suffix`, nunca pela string completa.
* **Capacidade, Dispersão e Colisões:** A tabela possui tamanho fixo de $8192$ posições ($2^{13}$). Como no máximo $3840$ entradas dinâmicas são inseridas antes de um reset, o fator de carga máximo é $\alpha = \frac{3840}{8192} \approx 0{,}469 < 0{,}5$, garantindo cadeias de sondagem curtas. A função de dispersão faz uma mistura por deslocamentos, XOR e multiplicação por uma constante ímpar (`key ^= key >> 16; key *= 0x7FEB352D; key ^= key >> 15;`) seguida de máscara `& 8191`, resolvendo colisões via sondagem linear circular `(idx + 1) & 8191`.
* **Justificativa e Complexidade:** Todas as operações de busca e inserção executam em **tempo esperado $O(1)$**, independentemente do comprimento das sequências armazenadas, evitando o custo $O(n \cdot L)$ (com $L$ o comprimento das cadeias) que ocorreria ao utilizar strings inteiras como chave. Além disso, o vetor contínuo de 64 KB cabe na cache L2 e elimina alocações dinâmicas durante o laço principal.

### 3.2 Decodificador (Descompressão): Vetor Indexado Diretamente
* **Estrutura:** `DecoderDictionary` (`src/dictionary.hpp`), implementada como um vetor contíguo (`std::vector<Node>`) de $4096$ posições indexadas diretamente pelo código numérico de 12 bits lido.
* **Organização dos Nós:** Cada nó armazena `{prefix, suffix, first, length}` (índice do prefixo, byte sufixo, primeiro byte da cadeia e comprimento total da cadeia).
* **Justificativa e Complexidade:** A consulta pelo código lido ocorre em **tempo $O(1)$ no pior caso**. Manter `first` e `length` cacheados em cada nó permite obter o primeiro símbolo de qualquer cadeia em $O(1)$ (essencial para o caso especial **`KwKwK`**, quando $c_i = k$) e escrever a cadeia decodificada diretamente de trás para frente no buffer de saída em tempo proporcional apenas ao tamanho da sequência emitida, sem inversões ou concatenações custosas.

---

## 4. Tratamento do Dicionário Cheio

Adotou-se a estratégia de **Reset (Reinicialização)** ao atingir o limite máximo de $4096$ entradas ($k = 4096$), permitindo que o compressor se adapte a mudanças de contexto em arquivos grandes e heterogêneos:

1. **No Codificador:** Ao encontrar uma transição `(w, s)` inexistente quando $k = 4096$, emite-se o código `w`, limpa-se a tabela hash (retornando $k \leftarrow 256$) e inicia-se a nova cadeia com o símbolo isolado $w \leftarrow s$, descartando a inserção da transição que causou o transbordo.
2. **No Decodificador:** Cada código lido após o primeiro insere uma entrada enquanto $k < 4096$. Quando a inserção faz $k$ chegar a $4096$, a tabela **ainda não** é reiniciada. O reset ocorre ao processar o código **seguinte**, lido com $k = 4096$: ele é obrigatoriamente uma raiz ($0..255$), é emitido, nada é inserido, a tabela volta às raízes, $k \leftarrow 256$ e esse código passa a ser o anterior ($p$). O código posterior volta a inserir a partir da entrada $256$ (inclusive no padrão `KwKwK`).

---

## 5. Formato do Arquivo Comprimido (`.lzw`)

O arquivo comprimido é composto por um cabeçalho binário fixo de **16 bytes** seguido pelos códigos empacotados de 12 bits:

| Offset (Bytes) | Tamanho | Campo | Descrição Técnica |
| :--- | :--- | :--- | :--- |
| `0 .. 3` | 4 bytes | `Magic Number` | Assinatura ASCII `"LZW1"` (`0x4C 0x5A 0x57 0x31`) para validação do formato. |
| `4` | 1 byte | `Code Width` | Largura fixa dos códigos em bits (valor `12` / `0x0C`). |
| `5` | 1 byte | `Strategy` | Estratégia de dicionário cheio (`1` = Reset ao atingir 4096 entradas). |
| `6 .. 7` | 2 bytes | `Reserved` | Bytes reservados para alinhamento (`0x00 0x00`). |
| `8 .. 15` | 8 bytes | `Original Size` | Tamanho original do arquivo em bytes (`uint64_t` Big-Endian). |

* **Ordem dos Bits (MSB-First):** Os códigos de 12 bits são inseridos em um acumulador a partir do bit mais significativo (*Most Significant Bit first*). Dessa forma, cada par de códigos consecutivos (24 bits) ocupa exatamente 3 bytes contíguos no arquivo.
* **Término dos Dados:** Caso o total de códigos emitidos seja ímpar, os 4 bits finais do último código são deslocados para a metade superior do último byte e preenchidos com zeros nos 4 bits menos significativos (*padding*). Na descompressão, bits remanescentes insuficientes para formar 12 bits ao atingir EOF são descartados, e o total de bytes restaurados é validado contra o campo `Original Size` do cabeçalho.
* **Sem checksum:** uma corrupção que preserve a estrutura do fluxo e o tamanho total não é detectada.
* **Validações na Descompressão:** São rejeitados como malformados: bytes reservados diferentes de zero; um byte ou mais além do último código; e, no ponto de *reset*, um código que não seja raiz (`>= 256`).

---

## 6. Testes de Integridade e Taxas de Compressão

Todos os arquivos foram validados comprimindo a entrada, descomprimindo o resultado e verificando a identidade byte a byte com `cmp` / `md5sum`. A taxa de compressão é calculada como $\text{Taxa} = \frac{\text{Tamanho Comprimido}}{\text{Tamanho Original}}$ (valores menores que `1,0` indicam redução de tamanho).

| Categoria de Teste | Arquivo | Tamanho Original | Tamanho Comprimido | Taxa (Comp/Orig) | Tempo Total (Comp + Desc) |
| :--- | :--- | :--- | :--- | :--- | :--- |
| Texto / Código-fonte | `codigo_fonte.cpp` | 29.584 B | 14.298 B | 0,483 | 3,28 ms |
| Imagem sem compressão | `imagem.bmp` | 786.486 B | 551.281 B | 0,701 | 15,88 ms |
| Arquivo já comprimido | `especificacao.pdf` | 72.218 B | 101.763 B | 1,409 | 4,89 ms |
| Borda: Arquivo vazio | `vazio.bin` | 0 B | 16 B | — (cabeçalho) | 2,08 ms |
| Borda: Arquivo de 1 byte | `um_byte.bin` | 1 B | 18 B | 18,000 | 2,25 ms |
| Borda: Byte único repetido | `repetido_1mb.bin` | 1.048.576 B | 2.188 B | 0,002 | 13,03 ms |
| Grande (múltiplos resets) | `corpus_15mb.bin` | 15.728.640 B | 10.551.667 B | 0,671 | 258,74 ms |

Medições em Ubuntu 24.04 (WSL 2), `g++` 13.3, processador AMD Ryzen 7 5700X. Cada tempo é a mediana de 7 execuções de compressão seguida de descompressão.

### Como recriar os arquivos da tabela

Na raiz do projeto, em `bash` com Python 3.12. Antes, copie o PDF do enunciado (72.218 B) para `arquivos_tabela/especificacao.pdf`.

```bash
mkdir -p arquivos_tabela && cd arquivos_tabela
cat ../src/{bitstream.hpp,bitstream.cpp,dictionary.hpp,dictionary.cpp,lzw.hpp,lzw.cpp,main.cpp} > codigo_fonte.cpp
: > vazio.bin
printf X > um_byte.bin
head -c 1048576 /dev/zero | tr '\0' A > repetido_1mb.bin
python3 - <<'FIM'
import random, struct

# imagem.bmp: imagem sintética 512x512, 24 bits (gradientes e xadrez)
pixels = bytearray()
for y in range(512):
    for x in range(512):
        pixels += bytes((x // 2, y // 2, 255 * ((x // 64 + y // 64) % 2)))
header = b"BM" + struct.pack("<IHHIIiiHHIIiiII", 54 + len(pixels), 0, 0, 54,
                             40, 512, 512, 1, 24, 0, len(pixels), 2835, 2835, 0, 0)
open("imagem.bmp", "wb").write(header + pixels)

# corpus_15mb.bin: 5 MB de frase repetida, 5 MB de pseudo-palavras e 5 MB de ruído
random.seed(54)
n = 5 * 1048576
frase = b"MATA54 compressao LZW. "
words = ["".join(random.choice("abcdefghij") for _ in range(random.randint(2, 8)))
         for _ in range(2000)]
texto = " ".join(random.choice(words) for _ in range(1200000)).encode()[:n]
open("corpus_15mb.bin", "wb").write((frase * (n // len(frase) + 1))[:n] + texto + random.randbytes(n))
FIM
cd ..
```

### Análise dos Resultados
* **Arquivos com redundância (código-fonte, imagem BMP, byte repetido):** todos diminuem. O byte repetido é o caso ideal (`0,002`), pois cada nova entrada do dicionário é um símbolo mais longa que a anterior. O código-fonte reduz para menos da metade (`0,483`). A imagem BMP reduz menos (`0,701`): os gradientes mudam de valor a cada poucos pixels e os três canais se intercalam, o que gera muitas sequências diferentes e enche o dicionário rapidamente.
* **Arquivos já comprimidos (PDF/ZIP/JPG):** têm alta entropia e raramente repetem cadeias, então quase cada código de 12 bits representa pouco mais de 1 byte. O PDF expande para `1,409`, dentro do limite previsto de até ~`1,5x`.
* **Desempenho:** no arquivo de 15 MB, com cerca de 1.800 reinicializações do dicionário, nenhuma operação passou de `0,2 s`, muito abaixo do limite de 60 segundos.
