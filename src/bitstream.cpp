#include "bitstream.hpp"
#include <stdexcept>

BitWriter::BitWriter(std::ofstream& out)
    : out_(out), bit_buffer_(0), bit_count_(0) {
    byte_buffer_.reserve(FLUSH_THRESHOLD + 16);
}

BitWriter::~BitWriter() {
    if (out_.is_open()) {
        try {
            flush();
        } catch (...) {
            // Evita excecao em destrutor
        }
    }
}

void BitWriter::writeCode(uint16_t code) {
    // Insere os 12 bits menos significativos de 'code' no acumulador (MSB-first)
    bit_buffer_ = (bit_buffer_ << 12) | (static_cast<uint32_t>(code) & 0x0FFFU);
    bit_count_ += 12;

    while (bit_count_ >= 8) {
        bit_count_ -= 8;
        uint8_t byte_out = static_cast<uint8_t>((bit_buffer_ >> bit_count_) & 0xFFU);
        byte_buffer_.push_back(byte_out);
    }

    if (byte_buffer_.size() >= FLUSH_THRESHOLD) {
        flushBufferToFile();
    }
}

void BitWriter::flush() {
    // Se sobraram 4 bits (numero impar de codigos de 12 bits), preenche com zeros a direita
    if (bit_count_ > 0) {
        uint8_t byte_out = static_cast<uint8_t>((bit_buffer_ << (8 - bit_count_)) & 0xFFU);
        byte_buffer_.push_back(byte_out);
        bit_buffer_ = 0;
        bit_count_ = 0;
    }
    flushBufferToFile();
}

void BitWriter::flushBufferToFile() {
    if (!byte_buffer_.empty()) {
        out_.write(reinterpret_cast<const char*>(byte_buffer_.data()),
                   static_cast<std::streamsize>(byte_buffer_.size()));
        if (!out_) {
            throw std::runtime_error("Erro de escrita no arquivo de saida.");
        }
        byte_buffer_.clear();
    }
}

BitReader::BitReader(std::ifstream& in)
    : in_(in),
      bit_buffer_(0),
      bit_count_(0),
      byte_buffer_(65536),
      buffer_pos_(0),
      buffer_len_(0) {}

bool BitReader::fillBuffer() {
    in_.read(reinterpret_cast<char*>(byte_buffer_.data()),
             static_cast<std::streamsize>(byte_buffer_.size()));
    buffer_len_ = static_cast<std::size_t>(in_.gcount());
    buffer_pos_ = 0;
    return buffer_len_ > 0;
}

bool BitReader::readCode(uint16_t& code) {
    while (bit_count_ < 12) {
        if (buffer_pos_ >= buffer_len_) {
            if (!fillBuffer()) {
                // Fim do arquivo: bits remanescentes (< 12) sao padding e sao descartados
                return false;
            }
        }
        uint8_t next_byte = byte_buffer_[buffer_pos_++];
        bit_buffer_ = (bit_buffer_ << 8) | static_cast<uint32_t>(next_byte);
        bit_count_ += 8;
    }

    bit_count_ -= 12;
    code = static_cast<uint16_t>((bit_buffer_ >> bit_count_) & 0x0FFFU);
    return true;
}
