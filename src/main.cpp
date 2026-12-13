#include "lzw.hpp"

#include <exception>
#include <iostream>
#include <string>

namespace {

void printUsage(std::ostream& os) {
    os << "Uso: ./lzw_tool [--debug] <MODO> <arquivo_entrada> <arquivo_saida>\n"
       << "  --debug : opcional (deve preceder o modo); exibe rastro passo a passo\n"
       << "  --com   : comprime <arquivo_entrada> para <arquivo_saida>\n"
       << "  --desc  : descomprime <arquivo_entrada> para <arquivo_saida>\n";
}

} // namespace

int main(int argc, char* argv[]) {
    std::ios::sync_with_stdio(false);

    bool debug = false;
    int arg_idx = 1;

    if (argc < 4 || argc > 5) {
        std::cerr << "Erro: numero invalido de argumentos.\n";
        printUsage(std::cerr);
        return 1;
    }

    if (std::string(argv[arg_idx]) == "--debug") {
        debug = true;
        ++arg_idx;
    }

    // Apos tratar eventual --debug, devem restar exatamente 3 argumentos: <MODO> <in> <out>
    if (argc - arg_idx != 3) {
        std::cerr << "Erro: ordem ou quantidade invalida de parametros (--debug deve preceder <MODO>).\n";
        printUsage(std::cerr);
        return 1;
    }

    std::string mode = argv[arg_idx];
    std::string input_path = argv[arg_idx + 1];
    std::string output_path = argv[arg_idx + 2];

    try {
        if (mode == "--com") {
            compressFile(input_path, output_path, debug);
        } else if (mode == "--desc") {
            decompressFile(input_path, output_path, debug);
        } else {
            std::cerr << "Erro: modo invalido '" << mode << "'. Use --com ou --desc.\n";
            printUsage(std::cerr);
            return 1;
        }
    } catch (const std::exception& ex) {
        std::cerr << "Erro: " << ex.what() << "\n";
        return 1;
    }

    return 0;
}
