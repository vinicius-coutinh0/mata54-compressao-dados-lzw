#include "lzw.hpp"
#include "bitstream.hpp"
#include "dictionary.hpp"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <vector>

namespace {

constexpr uint8_t MAGIC[4] = {'L', 'Z', 'W', '1'};
constexpr uint8_t CODE_WIDTH_BITS = 12;
constexpr uint8_t STRATEGY_RESET = 1;
constexpr std::size_t HEADER_SIZE = 16;

// Formata um unico byte de forma legivel para o modo --debug
std::string formatByteChar(uint8_t b) {
    if (b >= 32 && b <= 126 && b != '\'' && b != '\\') {
        return std::string("'") + static_cast<char>(b) + "'";
    }
    char buf[8];
    std::snprintf(buf, sizeof(buf), "'\\x%02x'", b);
    return std::string(buf);
}

// Formata uma sequencia de bytes de forma legivel para o modo --debug
std::string formatBytesString(const std::string& raw) {
    std::ostringstream oss;
    oss << '"';
    for (unsigned char c : raw) {
        if (c >= 32 && c <= 126 && c != '"' && c != '\\') {
            oss << static_cast<char>(c);
        } else if (c == '\n') {
            oss << "\\n";
        } else if (c == '\r') {
            oss << "\\r";
        } else if (c == '\t') {
            oss << "\\t";
        } else {
            char buf[8];
            std::snprintf(buf, sizeof(buf), "\\x%02x", c);
            oss << buf;
        }
    }
    oss << '"';
    return oss.str();
}

void writeHeader(std::ofstream& out, uint64_t original_size) {
    uint8_t header[HEADER_SIZE] = {0};
    header[0] = MAGIC[0];
    header[1] = MAGIC[1];
    header[2] = MAGIC[2];
    header[3] = MAGIC[3];
    header[4] = CODE_WIDTH_BITS;
    header[5] = STRATEGY_RESET;
    header[6] = 0;
    header[7] = 0;

    // Tamanho original em 64 bits Big-Endian
    for (int i = 0; i < 8; ++i) {
        header[8 + i] = static_cast<uint8_t>((original_size >> ((7 - i) * 8)) & 0xFFULL);
    }

    out.write(reinterpret_cast<const char*>(header), HEADER_SIZE);
    if (!out) {
        throw std::runtime_error("Falha ao escrever o cabecalho do arquivo comprimido.");
    }
}

uint64_t readAndValidateHeader(std::ifstream& in) {
    uint8_t header[HEADER_SIZE] = {0};
    in.read(reinterpret_cast<char*>(header), HEADER_SIZE);
    if (in.gcount() != static_cast<std::streamsize>(HEADER_SIZE)) {
        throw std::runtime_error("Arquivo comprimido invalido ou truncado (cabecalho incompleto).");
    }

    if (header[0] != MAGIC[0] || header[1] != MAGIC[1] ||
        header[2] != MAGIC[2] || header[3] != MAGIC[3]) {
        throw std::runtime_error("Arquivo comprimido invalido (magic number incorreto).");
    }

    if (header[4] != CODE_WIDTH_BITS) {
        throw std::runtime_error("Largura de codigo nao suportada no cabecalho.");
    }

    if (header[5] != STRATEGY_RESET) {
        throw std::runtime_error("Estrategia de dicionario cheio nao suportada no cabecalho.");
    }

    if (header[6] != 0 || header[7] != 0) {
        throw std::runtime_error("Arquivo comprimido invalido (bytes reservados diferentes de zero).");
    }

    uint64_t original_size = 0;
    for (int i = 0; i < 8; ++i) {
        original_size = (original_size << 8) | static_cast<uint64_t>(header[8 + i]);
    }
    return original_size;
}

void validateInputFile(const std::string& path) {
    std::error_code ec;
    if (!std::filesystem::exists(path, ec) || std::filesystem::is_directory(path, ec)) {
        throw std::runtime_error("Arquivo de entrada inexistente ou invalido: " + path);
    }
}

// Recusa usar o mesmo arquivo como entrada e saida: abrir a saida com
// truncamento destruiria a entrada antes da leitura.
void rejectSameFile(const std::string& input_path, const std::string& output_path) {
    std::error_code ec;
    if (std::filesystem::equivalent(input_path, output_path, ec)) {
        throw std::runtime_error("Arquivo de entrada e de saida nao podem ser o mesmo: " + output_path);
    }
}

// Arquivo de saida que so passa a existir se a operacao terminar com sucesso.
// Os dados vao para um temporario, renomeado em commit(); sem commit(), o
// destrutor o apaga. Destinos especiais (/dev/null, pipes, links simbolicos)
// sao abertos diretamente, pois nao podem ser substituidos por renomeacao.
class OutputFile {
public:
    explicit OutputFile(const std::string& path) : path_(path), write_path_(path) {
        namespace fs = std::filesystem;
        std::error_code ec;
        const fs::file_type type = fs::symlink_status(path, ec).type();
        if (type == fs::file_type::regular || type == fs::file_type::not_found) {
            // Escolhe um nome livre para nao sobrescrever arquivos existentes
            write_path_ = path + ".tmp";
            for (int i = 1; fs::exists(fs::symlink_status(write_path_, ec)); ++i) {
                write_path_ = path + ".tmp" + std::to_string(i);
            }
        }
        stream_.open(write_path_, std::ios::binary | std::ios::trunc);
        if (!stream_.is_open()) {
            throw std::runtime_error("Nao foi possivel criar o arquivo de saida: " + path);
        }
    }

    ~OutputFile() {
        if (!committed_ && write_path_ != path_) {
            stream_.close();
            std::error_code ec;
            std::filesystem::remove(write_path_, ec);
        }
    }

    OutputFile(const OutputFile&) = delete;
    OutputFile& operator=(const OutputFile&) = delete;

    std::ofstream& stream() { return stream_; }

    // Fecha o arquivo, confere a escrita e o move para o nome definitivo.
    void commit() {
        stream_.close();
        if (!stream_) {
            throw std::runtime_error("Erro de escrita no arquivo de saida: " + path_);
        }
        if (write_path_ != path_) {
            std::error_code ec;
            std::filesystem::rename(write_path_, path_, ec);
            if (ec) {
                throw std::runtime_error("Nao foi possivel criar o arquivo de saida: " + path_);
            }
        }
        committed_ = true;
    }

private:
    std::string path_;       // destino final pedido pelo usuario
    std::string write_path_; // onde os dados sao gravados ate o commit()
    std::ofstream stream_;
    bool committed_ = false;
};

} // namespace

void compressFile(const std::string& input_path,
                  const std::string& output_path,
                  bool debug) {
    validateInputFile(input_path);

    std::ifstream in(input_path, std::ios::binary);
    if (!in.is_open()) {
        throw std::runtime_error("Nao foi possivel abrir o arquivo de entrada: " + input_path);
    }

    std::error_code ec;
    uint64_t file_size = std::filesystem::file_size(input_path, ec);
    if (ec) {
        throw std::runtime_error("Nao foi possivel obter o tamanho do arquivo: " + input_path);
    }

    rejectSameFile(input_path, output_path);
    OutputFile output(output_path);
    std::ofstream& out = output.stream();

    writeHeader(out, file_size);

    if (debug) {
        std::cout << std::left
                  << std::setw(8) << "passo" << " | "
                  << std::setw(18) << "string" << " | "
                  << std::setw(7) << "emite" << " | "
                  << "nova entrada\n";
        std::cout << std::string(68, '-') << "\n";
    }

    // Caso de borda: arquivo vazio (n = 0)
    if (file_size == 0) {
        // Arquivos especiais (ex.: /proc) informam tamanho 0 mas tem conteudo
        if (in.peek() != std::ifstream::traits_type::eof() || in.bad()) {
            throw std::runtime_error("Tamanho do arquivo de entrada nao confere com o conteudo: " + input_path);
        }
        output.commit();
        return;
    }

    BitWriter writer(out);
    EncoderDictionary dict;
    uint16_t k = ALPHABET_SIZE; // Proximo codigo disponivel (256..4095)

    // Buffer de leitura em blocos para alto desempenho em arquivos de ate 20 MB
    std::vector<uint8_t> read_buf(65536);
    in.read(reinterpret_cast<char*>(read_buf.data()),
            static_cast<std::streamsize>(read_buf.size()));
    std::size_t bytes_read = static_cast<std::size_t>(in.gcount());

    if (bytes_read == 0) {
        throw std::runtime_error("Falha ao ler o arquivo de entrada: " + input_path);
    }
    uint64_t total_read = bytes_read;

    uint16_t w = read_buf[0]; // Codigo da palavra atual p
    std::string current_str;
    if (debug) {
        current_str.push_back(static_cast<char>(read_buf[0]));
    }

    uint64_t step = 0;
    std::size_t idx = 1;

    while (true) {
        while (idx < bytes_read) {
            uint8_t s = read_buf[idx++];
            uint16_t next_code = 0;

            if (dict.find(w, s, next_code)) {
                w = next_code;
                if (debug) {
                    current_str.push_back(static_cast<char>(s));
                }
            } else {
                writer.writeCode(w);
                ++step;

                if (k < MAX_DICT_SIZE) {
                    dict.insert(w, s, k);
                    if (debug) {
                        std::string new_word = current_str + static_cast<char>(s);
                        std::ostringstream entry_info;
                        entry_info << k << "=(" << w << "," << formatByteChar(s) << ") "
                                   << formatBytesString(new_word);
                        std::cout << std::left
                                  << std::setw(8) << step << " | "
                                  << std::setw(18) << formatBytesString(current_str) << " | "
                                  << std::setw(7) << w << " | "
                                  << entry_info.str() << "\n";
                    }
                    ++k;
                } else {
                    // Dicionario cheio (k == 4096): estrategia RESET
                    if (debug) {
                        std::cout << std::left
                                  << std::setw(8) << step << " | "
                                  << std::setw(18) << formatBytesString(current_str) << " | "
                                  << std::setw(7) << w << " | "
                                  << "[DICIONARIO CHEIO: RESET -> k=256]\n";
                    }
                    dict.clear();
                    k = ALPHABET_SIZE;
                }

                w = s;
                if (debug) {
                    current_str.assign(1, static_cast<char>(s));
                }
            }
        }

        in.read(reinterpret_cast<char*>(read_buf.data()),
                static_cast<std::streamsize>(read_buf.size()));
        bytes_read = static_cast<std::size_t>(in.gcount());
        total_read += bytes_read;
        idx = 0;
        if (bytes_read == 0) {
            break;
        }
    }

    // O cabecalho ja registra file_size: erro de leitura ou entrada alterada
    // durante a compressao produziria um arquivo que nao pode ser restaurado.
    if (in.bad() || total_read != file_size) {
        throw std::runtime_error("Falha ao ler o arquivo de entrada por completo: " + input_path);
    }

    // Emite o codigo final restante
    writer.writeCode(w);
    ++step;
    if (debug) {
        std::cout << std::left
                  << std::setw(8) << step << " | "
                  << std::setw(18) << formatBytesString(current_str) << " | "
                  << std::setw(7) << w << " | -\n";
    }

    writer.flush();
    output.commit();
}

void decompressFile(const std::string& input_path,
                    const std::string& output_path,
                    bool debug) {
    validateInputFile(input_path);

    std::ifstream in(input_path, std::ios::binary);
    if (!in.is_open()) {
        throw std::runtime_error("Nao foi possivel abrir o arquivo de entrada: " + input_path);
    }

    uint64_t original_size = readAndValidateHeader(in);

    rejectSameFile(input_path, output_path);
    OutputFile output(output_path);
    std::ofstream& out = output.stream();

    if (debug) {
        std::cout << std::left
                  << std::setw(8) << "passo" << " | "
                  << std::setw(11) << "codigo lido" << " | "
                  << std::setw(18) << "string" << " | "
                  << "nova entrada\n";
        std::cout << std::string(72, '-') << "\n";
    }

    // Caso de borda: arquivo original vazio (0 bytes)
    if (original_size == 0) {
        uint16_t extra_code = 0;
        BitReader check_reader(in);
        if (check_reader.readCode(extra_code) || check_reader.hasExtraBytes()) {
            throw std::runtime_error("Arquivo comprimido inconsistente: dados extras para tamanho original 0.");
        }
        output.commit();
        return;
    }

    BitReader reader(in);
    DecoderDictionary dict;
    uint16_t k = ALPHABET_SIZE;

    uint16_t c0 = 0;
    if (!reader.readCode(c0)) {
        throw std::runtime_error("Arquivo comprimido truncado: nenhum codigo encontrado.");
    }
    if (c0 >= ALPHABET_SIZE) {
        throw std::runtime_error("Arquivo comprimido corrompido: primeiro codigo fora do alfabeto base.");
    }

    std::vector<uint8_t> out_buffer;
    out_buffer.reserve(65536 + MAX_DICT_SIZE);

    uint64_t total_written = 0;
    dict.decodeTo(c0, out_buffer);
    total_written += out_buffer.size();

    uint64_t step = 1;
    if (debug) {
        std::string s0 = dict.decodeString(c0);
        std::cout << std::left
                  << std::setw(8) << step << " | "
                  << std::setw(11) << c0 << " | "
                  << std::setw(18) << formatBytesString(s0) << " | -\n";
    }

    uint16_t p = c0;
    uint16_t c_i = 0;

    while (reader.readCode(c_i)) {
        ++step;
        uint8_t x_first = 0;
        bool is_kwkwk = false;

        // Com o dicionario cheio, o codificador ja reiniciou: o proximo codigo
        // so pode ser uma raiz. Outro valor deixaria p apontando para um no
        // descartado pelo reset.
        if (k == MAX_DICT_SIZE && c_i >= ALPHABET_SIZE) {
            throw std::runtime_error("Arquivo comprimido corrompido: codigo invalido apos reset do dicionario.");
        }

        if (c_i < k) {
            x_first = dict.firstByte(c_i);
            dict.decodeTo(c_i, out_buffer);
            total_written += dict.length(c_i);
        } else if (c_i == k) {
            // Caso especial KwKwK: x = p . p[0]
            is_kwkwk = true;
            x_first = dict.firstByte(p);
            dict.decodeTo(p, out_buffer);
            out_buffer.push_back(x_first);
            total_written += static_cast<uint64_t>(dict.length(p)) + 1;
        } else {
            throw std::runtime_error("Arquivo comprimido corrompido: codigo fora dos limites do dicionario.");
        }

        // Espelha a insercao ou reset do codificador (um passo atras)
        if (k < MAX_DICT_SIZE) {
            dict.insert(k, p, x_first);
            if (debug) {
                std::string sx = dict.decodeString(c_i);
                std::string new_entry = dict.decodeString(k);
                std::ostringstream entry_info;
                entry_info << k << "=(" << p << "," << formatByteChar(x_first) << ") "
                           << formatBytesString(new_entry);
                if (is_kwkwk) {
                    entry_info << " [KwKwK]";
                }
                std::cout << std::left
                          << std::setw(8) << step << " | "
                          << std::setw(11) << c_i << " | "
                          << std::setw(18) << formatBytesString(sx) << " | "
                          << entry_info.str() << "\n";
            }
            ++k;
        } else {
            // Dicionario cheio (k == 4096): sincroniza o RESET com o codificador
            if (debug) {
                std::string sx = dict.decodeString(c_i);
                std::cout << std::left
                          << std::setw(8) << step << " | "
                          << std::setw(11) << c_i << " | "
                          << std::setw(18) << formatBytesString(sx) << " | "
                          << "[DICIONARIO CHEIO: RESET -> k=256]\n";
            }
            dict.reset();
            k = ALPHABET_SIZE;
        }

        p = c_i;

        if (out_buffer.size() >= 65536) {
            out.write(reinterpret_cast<const char*>(out_buffer.data()),
                      static_cast<std::streamsize>(out_buffer.size()));
            if (!out) {
                throw std::runtime_error("Erro de escrita no arquivo descomprimido.");
            }
            out_buffer.clear();
        }
    }

    if (reader.hasExtraBytes()) {
        throw std::runtime_error("Arquivo comprimido corrompido: bytes sobrando no fim (dados extras ou arquivo truncado).");
    }

    if (!out_buffer.empty()) {
        out.write(reinterpret_cast<const char*>(out_buffer.data()),
                  static_cast<std::streamsize>(out_buffer.size()));
        if (!out) {
            throw std::runtime_error("Erro de escrita no arquivo descomprimido.");
        }
    }

    if (total_written != original_size) {
        throw std::runtime_error("Arquivo comprimido corrompido: tamanho restaurado diverge do cabecalho.");
    }
    output.commit();
}
