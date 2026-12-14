#include "dictionary.hpp"
#include <algorithm>
#include <cstddef>

// ============================================================================
// Implementacao de EncoderDictionary
// ============================================================================

EncoderDictionary::EncoderDictionary()
    : table_(TABLE_CAPACITY, Slot{EMPTY_KEY, 0}) {}

void EncoderDictionary::clear() {
    std::fill(table_.begin(), table_.end(), Slot{EMPTY_KEY, 0});
}

bool EncoderDictionary::find(uint16_t prefix, uint8_t suffix, uint16_t& out_code) const {
    uint32_t key = packKey(prefix, suffix);
    uint32_t idx = hashKey(key);

    while (true) {
        const Slot& slot = table_[idx];
        if (slot.key == EMPTY_KEY) {
            return false;
        }
        if (slot.key == key) {
            out_code = slot.code;
            return true;
        }
        idx = (idx + 1) & TABLE_MASK;
    }
}

void EncoderDictionary::insert(uint16_t prefix, uint8_t suffix, uint16_t code) {
    uint32_t key = packKey(prefix, suffix);
    uint32_t idx = hashKey(key);

    while (table_[idx].key != EMPTY_KEY) {
        if (table_[idx].key == key) {
            table_[idx].code = code;
            return;
        }
        idx = (idx + 1) & TABLE_MASK;
    }
    table_[idx] = Slot{key, code};
}

// ============================================================================
// Implementacao de DecoderDictionary
// ============================================================================

DecoderDictionary::DecoderDictionary() : nodes_(MAX_DICT_SIZE) {
    reset();
}

void DecoderDictionary::reset() {
    for (uint16_t i = 0; i < ALPHABET_SIZE; ++i) {
        uint8_t b = static_cast<uint8_t>(i);
        nodes_[i] = Node{-1, b, b, 1};
    }
}

void DecoderDictionary::insert(uint16_t code, uint16_t prefix, uint8_t suffix) {
    const Node& pref_node = nodes_[prefix];
    nodes_[code] = Node{
        static_cast<int16_t>(prefix),
        suffix,
        pref_node.first,
        static_cast<uint16_t>(pref_node.length + 1)
    };
}

uint8_t DecoderDictionary::firstByte(uint16_t code) const {
    return nodes_[code].first;
}

uint16_t DecoderDictionary::length(uint16_t code) const {
    return nodes_[code].length;
}

void DecoderDictionary::decodeTo(uint16_t code, std::vector<uint8_t>& out_bytes) const {
    uint16_t len = nodes_[code].length;
    std::size_t base_pos = out_bytes.size();
    out_bytes.resize(base_pos + len);

    int16_t curr = static_cast<int16_t>(code);
    for (std::size_t offset = len; offset > 0; --offset) {
        const Node& node = nodes_[static_cast<uint16_t>(curr)];
        out_bytes[base_pos + offset - 1] = node.suffix;
        curr = node.prefix;
    }
}

std::string DecoderDictionary::decodeString(uint16_t code) const {
    std::vector<uint8_t> tmp;
    decodeTo(code, tmp);
    return std::string(reinterpret_cast<const char*>(tmp.data()), tmp.size());
}
