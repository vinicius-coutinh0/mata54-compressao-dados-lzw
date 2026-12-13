#ifndef BITSTREAM_HPP
#define BITSTREAM_HPP

#include <cstddef>
#include <cstdint>
#include <fstream>
#include <vector>

// Empacota codigos de 12 bits em fluxo de bytes usando ordem MSB-first.
// Dois codigos de 12 bits ocupam exatamente 3 bytes (24 bits).
class BitWriter {
public:
    explicit BitWriter(std::ofstream& out);
    ~BitWriter();

    void writeCode(uint16_t code);
    void flush();

private:
    std::ofstream& out_;
    uint32_t bit_buffer_;
    int bit_count_;
    std::vector<uint8_t> byte_buffer_;

    static constexpr std::size_t FLUSH_THRESHOLD = 65536;
    void flushBufferToFile();
};

// Desempacota codigos de 12 bits a partir de um fluxo de bytes (MSB-first).
class BitReader {
public:
    explicit BitReader(std::ifstream& in);

    // Le o proximo codigo de 12 bits. Retorna false ao atingir EOF
    // (descartando eventuais bits de preenchimento < 12 bits no ultimo byte).
    bool readCode(uint16_t& code);

    // Valido apos readCode() retornar false: o preenchimento legitimo tem no
    // maximo 4 bits, entao 8 ou mais bits sobrando indicam bytes a mais.
    bool hasExtraBytes() const { return bit_count_ >= 8; }

private:
    std::ifstream& in_;
    uint32_t bit_buffer_;
    int bit_count_;
    std::vector<uint8_t> byte_buffer_;
    std::size_t buffer_pos_;
    std::size_t buffer_len_;

    bool fillBuffer();
};

#endif // BITSTREAM_HPP
