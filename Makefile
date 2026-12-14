CXX      := g++
CXXFLAGS := -std=c++17 -O3 -Wall -Wextra -pedantic
TARGET   := lzw_tool
SRCS     := src/main.cpp src/bitstream.cpp src/dictionary.cpp src/lzw.cpp
OBJS     := $(SRCS:.cpp=.o)
DEPS     := $(OBJS:.o=.d)
TEST_DIR := test_tmp

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(CXXFLAGS) -o $(TARGET) $(OBJS)

src/%.o: src/%.cpp
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@

# Dependencias de cabecalhos geradas pelo compilador (-MMD)
-include $(DEPS)

clean:
	rm -f $(OBJS) $(DEPS) $(TARGET)
	rm -rf $(TEST_DIR)

# Bateria automatizada de testes de integridade e casos de borda
# (usa apenas ferramentas de shell e uma pasta local, removida ao final)
test: $(TARGET)
	@echo "=== Executando testes automatizados ==="
	@rm -rf $(TEST_DIR) && mkdir -p $(TEST_DIR)
	@# 1. Arquivo vazio (0 bytes)
	@: > $(TEST_DIR)/vazio.bin
	@./$(TARGET) --com $(TEST_DIR)/vazio.bin $(TEST_DIR)/vazio.lzw
	@./$(TARGET) --desc $(TEST_DIR)/vazio.lzw $(TEST_DIR)/vazio.out
	@cmp $(TEST_DIR)/vazio.bin $(TEST_DIR)/vazio.out
	@echo "[OK] Caso de borda: arquivo vazio"
	@# 2. Arquivo de 1 byte
	@printf "X" > $(TEST_DIR)/um_byte.bin
	@./$(TARGET) --com $(TEST_DIR)/um_byte.bin $(TEST_DIR)/um_byte.lzw
	@./$(TARGET) --desc $(TEST_DIR)/um_byte.lzw $(TEST_DIR)/um_byte.out
	@cmp $(TEST_DIR)/um_byte.bin $(TEST_DIR)/um_byte.out
	@echo "[OK] Caso de borda: 1 byte"
	@# 3. Caso KwKwK (ABABABA) com modo --debug
	@printf "ABABABA" > $(TEST_DIR)/abababa.txt
	@./$(TARGET) --debug --com $(TEST_DIR)/abababa.txt $(TEST_DIR)/abababa.lzw
	@./$(TARGET) --debug --desc $(TEST_DIR)/abababa.lzw $(TEST_DIR)/abababa.out
	@cmp $(TEST_DIR)/abababa.txt $(TEST_DIR)/abababa.out
	@echo "[OK] Caso KwKwK e modo --debug"
	@# 4. Arquivo grande com multiplas reinicializacoes (resets) do dicionario
	@{ yes ABCD | head -c 200000; head -c 150000 /dev/urandom; yes UFBA_MATA54_ | head -c 600000; } > $(TEST_DIR)/grande.bin
	@./$(TARGET) --com $(TEST_DIR)/grande.bin $(TEST_DIR)/grande.lzw
	@./$(TARGET) --desc $(TEST_DIR)/grande.lzw $(TEST_DIR)/grande.out
	@cmp $(TEST_DIR)/grande.bin $(TEST_DIR)/grande.out
	@echo "[OK] Arquivo grande com multiplos resets do dicionario"
	@# 5. Entrada igual a saida deve ser recusada, preservando o arquivo
	@cp $(TEST_DIR)/abababa.txt $(TEST_DIR)/mesmo.txt
	@! ./$(TARGET) --com $(TEST_DIR)/mesmo.txt $(TEST_DIR)/mesmo.txt 2>/dev/null
	@cmp $(TEST_DIR)/abababa.txt $(TEST_DIR)/mesmo.txt
	@echo "[OK] Entrada igual a saida recusada"
	@# 6. Arquivo comprimido truncado: erro e nenhuma saida parcial
	@head -c 5000 $(TEST_DIR)/grande.lzw > $(TEST_DIR)/truncado.lzw
	@! ./$(TARGET) --desc $(TEST_DIR)/truncado.lzw $(TEST_DIR)/truncado.out 2>/dev/null
	@test ! -e $(TEST_DIR)/truncado.out && test ! -e $(TEST_DIR)/truncado.out.tmp
	@echo "[OK] Erro na descompressao nao deixa saida parcial"
	@rm -rf $(TEST_DIR)
	@echo "=== Todos os testes passaram com sucesso! ==="

.PHONY: all clean test
