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
* **Capacidade, Dispersão e Colisões:** A tabela possui tamanho fixo de $8192$ posições ($2^{13}$). Como no máximo $3840$ entradas dinâmicas são inseridas antes de um reset, o fator de carga máximo é $\alpha = \frac{3840}{8192} \approx 0{,}469 < 0{,}5$, garantindo cadeias de sondagem curtas. A função de dispersão aplica mistura bit a bit estilo MurmurHash3 (`key ^= key >> 16; key *= 0x7FEB352D; key ^= key >> 15;`) seguida de máscara `& 8191`, resolvendo colisões via sondagem linear circular `(idx + 1) & 8191`.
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
| Texto / Código-fonte | `codigo_fonte.cpp` | 25.283 B | 11.682 B | 0,462 | 7,87 ms |
| Imagem sem compressão | `imagem.bmp` | 786.486 B | 158.509 B | 0,202 | 24,82 ms |
| Arquivo já comprimido | `arquivo_comprimido.zip` | 262.340 B | 382.768 B | 1,459 | 23,16 ms |
| Borda: Arquivo vazio | `vazio.bin` | 0 B | 16 B | — (cabeçalho) | 6,55 ms |
| Borda: Arquivo de 1 byte | `um_byte.bin` | 1 B | 18 B | 18,000 | 6,87 ms |
| Borda: Byte único repetido | `repetido_1mb.bin` | 1.048.576 B | 2.188 B | 0,002 | 23,19 ms |
| Grande (múltiplos resets) | `corpus_15mb.bin` | 15.728.640 B | 10.205.307 B | 0,649 | 589,59 ms |

O arquivo `codigo_fonte.cpp` é a concatenação, nesta ordem, dos fontes da versão inicial do projeto (commit `e3422ac`): `bitstream.hpp`, `bitstream.cpp`, `dictionary.hpp`, `dictionary.cpp`, `lzw.hpp`, `lzw.cpp` e `main.cpp`. Os fontes atuais são maiores e dão outra taxa.

### Análise dos Resultados
* **Arquivos com redundância (código-fonte, imagem BMP, byte repetido):** Apresentam forte redução de tamanho (taxas entre `0,002` e `0,462`), pois sequências repetitivas são rapidamente incorporadas ao dicionário e substituídas por códigos únicos de 12 bits.
* **Arquivos já comprimidos (ZIP/JPG/PDF):** Possuem alta entropia e distribuição estatística quase uniforme de bytes; como raramente ocorrem cadeias repetidas, o codificador emite majoritariamente códigos de 12 bits (1,5 byte) para símbolos isolados de 1 byte, resultando na expansão esperada de `1,459` (dentro do limite previsto de até ~`1,5x`).
* **Desempenho:** Mesmo no arquivo de 15 MB com múltiplas reinicializações completas do dicionário, o ciclo completo de compressão e descompressão levou apenas `0,59 s` (bem abaixo do limite de 60 segundos por operação).
