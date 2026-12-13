CXX      := g++
CXXFLAGS := -std=c++17 -O3 -Wall -Wextra -pedantic
TARGET   := lzw_tool
SRCS     := src/main.cpp src/bitstream.cpp src/dictionary.cpp src/lzw.cpp
OBJS     := $(SRCS:.cpp=.o)

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(CXXFLAGS) -o $(TARGET) $(OBJS)

src/%.o: src/%.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET)

# Bateria automatizada de testes de integridade e casos de borda
test: $(TARGET)
	@echo "=== Executando testes automatizados ==="
	@mkdir -p /tmp/lzw_tests
	@# 1. Arquivo vazio (0 bytes)
	@: > /tmp/lzw_tests/vazio.bin
	@./$(TARGET) --com /tmp/lzw_tests/vazio.bin /tmp/lzw_tests/vazio.lzw
	@./$(TARGET) --desc /tmp/lzw_tests/vazio.lzw /tmp/lzw_tests/vazio.out
	@cmp /tmp/lzw_tests/vazio.bin /tmp/lzw_tests/vazio.out
	@echo "[OK] Caso de borda: arquivo vazio"
	@# 2. Arquivo de 1 byte
	@printf "X" > /tmp/lzw_tests/um_byte.bin
	@./$(TARGET) --com /tmp/lzw_tests/um_byte.bin /tmp/lzw_tests/um_byte.lzw
	@./$(TARGET) --desc /tmp/lzw_tests/um_byte.lzw /tmp/lzw_tests/um_byte.out
	@cmp /tmp/lzw_tests/um_byte.bin /tmp/lzw_tests/um_byte.out
	@echo "[OK] Caso de borda: 1 byte"
	@# 3. Caso KwKwK (ABABABA) com modo --debug
	@printf "ABABABA" > /tmp/lzw_tests/abababa.txt
	@./$(TARGET) --debug --com /tmp/lzw_tests/abababa.txt /tmp/lzw_tests/abababa.lzw
	@./$(TARGET) --debug --desc /tmp/lzw_tests/abababa.lzw /tmp/lzw_tests/abababa.out
	@cmp /tmp/lzw_tests/abababa.txt /tmp/lzw_tests/abababa.out
	@echo "[OK] Caso KwKwK e modo --debug"
	@# 4. Arquivo grande com multiplas reinicializacoes (resets) do dicionario
	@python3 -c "import os; open('/tmp/lzw_tests/grande.bin', 'wb').write(b'ABCD'*50000 + os.urandom(150000) + b'UFBA_MATA54_'*50000)"
	@./$(TARGET) --com /tmp/lzw_tests/grande.bin /tmp/lzw_tests/grande.lzw
	@./$(TARGET) --desc /tmp/lzw_tests/grande.lzw /tmp/lzw_tests/grande.out
	@cmp /tmp/lzw_tests/grande.bin /tmp/lzw_tests/grande.out
	@echo "[OK] Arquivo grande com multiplos resets do dicionario"
	@rm -rf /tmp/lzw_tests
	@echo "=== Todos os testes passaram com sucesso! ==="

.PHONY: all clean test
