#ifndef LZW_HPP
#define LZW_HPP

#include <string>

// Comprime 'input_path' e salva no formato LZW1 em 'output_path'.
// Se 'debug' for true, exibe o rastro passo a passo na saida padrao (stdout).
void compressFile(const std::string& input_path,
                  const std::string& output_path,
                  bool debug);

// Descomprime 'input_path' e restaura o arquivo original em 'output_path'.
// Se 'debug' for true, exibe o rastro passo a passo na saida padrao (stdout).
void decompressFile(const std::string& input_path,
                    const std::string& output_path,
                    bool debug);

#endif // LZW_HPP
