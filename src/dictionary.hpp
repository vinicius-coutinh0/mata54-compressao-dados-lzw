#ifndef DICTIONARY_HPP
#define DICTIONARY_HPP

#include <cstdint>
#include <string>
#include <vector>

constexpr uint16_t ALPHABET_SIZE = 256;
constexpr uint16_t MAX_DICT_SIZE = 4096; // 2^12 entradas (0..4095)

// ============================================================================
// 1. Dicionario do Codificador: Tabela Hash com Enderecamento Aberto
//    Chave: par (codigo_prefixo, byte_sufixo) -> codigo atribuido (256..4095)
// ============================================================================
class EncoderDictionary {
public:
    EncoderDictionary();

    void clear();

    // Busca (prefix, suffix) em tempo esperado O(1).
    // Retorna true se encontrado e preenche 'out_code'.
    bool find(uint16_t prefix, uint8_t suffix, uint16_t& out_code) const;

    // Insere novo par (prefix, suffix) com codigo 'code' em tempo esperado O(1).
    void insert(uint16_t prefix, uint8_t suffix, uint16_t code);

private:
    // Capacidade potencia de 2 (8192) para no maximo 3840 entradas dinamicas:
    // fator de carga maximo = 3840 / 8192 = 0.468 (< 0.5), garantindo sondagem curta.
    static constexpr uint32_t TABLE_CAPACITY = 8192;
    static constexpr uint32_t TABLE_MASK = TABLE_CAPACITY - 1;
    static constexpr uint32_t EMPTY_KEY = 0xFFFFFFFFU;

    struct Slot {
        uint32_t key;  // (prefix << 8) | suffix
        uint16_t code; // codigo LZW (256..4095)
    };

    std::vector<Slot> table_;

    static inline uint32_t packKey(uint16_t prefix, uint8_t suffix) noexcept {
        return (static_cast<uint32_t>(prefix) << 8) | static_cast<uint32_t>(suffix);
    }

    static inline uint32_t hashKey(uint32_t key) noexcept {
        key ^= key >> 16;
        key *= 0x7FEB352DU;
        key ^= key >> 15;
        return key & TABLE_MASK;
    }
};

// ============================================================================
// 2. Dicionario do Decodificador: Vetor Indexado Diretamente pelo Codigo
//    Cada no armazena (prefixo, sufixo, primeiro_byte, comprimento) -> O(1)
// ============================================================================
class DecoderDictionary {
public:
    DecoderDictionary();

    void reset();

    // Insere nova entrada no indice 'code' (256..4095) em tempo O(1).
    void insert(uint16_t code, uint16_t prefix, uint8_t suffix);

    // Retorna o primeiro byte da cadeia associada a 'code' em tempo O(1).
    uint8_t firstByte(uint16_t code) const;

    // Retorna o comprimento da cadeia associada a 'code' em tempo O(1).
    uint16_t length(uint16_t code) const;

    // Reconstroi a cadeia completa de 'code' e anexa diretamente em 'out_bytes'.
    void decodeTo(uint16_t code, std::vector<uint8_t>& out_bytes) const;

    // Reconstroi como string (usado apenas no modo --debug para exibicao).
    std::string decodeString(uint16_t code) const;

private:
    struct Node {
        int16_t prefix;   // -1 para raizes (0..255), senao indice do prefixo
        uint8_t suffix;   // ultimo byte da sequencia
        uint8_t first;    // primeiro byte da sequencia (cacheado para O(1))
        uint16_t length;  // tamanho total da sequencia (cacheado)
    };

    std::vector<Node> nodes_;
};

#endif // DICTIONARY_HPP
