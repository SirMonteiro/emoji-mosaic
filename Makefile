# Detecção do Sistema Operacional
ifeq ($(OS),Windows_NT)
    RM = del /Q /F
    CP = copy /Y
    MKDIR = mkdir
    ERR_IGNORE = 2>NUL || title Error
    TARGET = emoji-mosaic.exe
    LIBS = -lglfw3 -lopengl32 -lgdi32
else
    RM = rm -rf
    MKDIR = mkdir -p
    TARGET = emoji-mosaic.out
    UNAME_S := $(shell uname -s)

    ifeq ($(UNAME_S),Linux)
        LIBS = -lglfw -lGL -ldl -lpthread -lX11 -lXrandr -lXi
    endif
    ifeq ($(UNAME_S),Darwin)
        LIBS = -lglfw -framework OpenGL -lpthread
    endif
endif

# Configurações do Compilador
CXX = g++
CC = gcc
CXXFLAGS = -std=c++17 -Wall -O3
# Diretórios de include do projeto e do ImGui
INCLUDES = -Iinclude -Isrc -Iinclude/imgui -Iinclude/imgui/backends

# Mapeamento de Arquivos
# 1. Busca recursivamente no diretório src
SRCS_SRC := $(shell find src -name '*.cpp' -or -name '*.c' 2>/dev/null || dir /s /b src\*.cpp src\*.c)

# 2. Arquivos do ImGui (equivalente a include/imgui/imgui*.cpp)
SRCS_IMGUI := $(wildcard include/imgui/imgui*.cpp)

# 3. Backends específicos do ImGui
SRCS_BACKENDS := include/imgui/backends/imgui_impl_glfw.cpp \
                 include/imgui/backends/imgui_impl_opengl3.cpp

# Junta todos os arquivos fonte
SRCS := $(SRCS_SRC) $(SRCS_IMGUI) $(SRCS_BACKENDS)

# Gera a lista de objetos (.o) substituindo as extensões .cpp e .c
OBJS_CPP := $(patsubst %.cpp, %.o, $(filter %.cpp, $(SRCS)))
OBJS_C := $(patsubst %.c, %.o, $(filter %.c, $(SRCS)))
OBJS := $(OBJS_CPP) $(OBJS_C)

# Regras de Compilação
all: $(TARGET)

$(TARGET): $(OBJS)
	@$(MKDIR) bin $(ERR_IGNORE)
	$(CXX) $(CXXFLAGS) $(INCLUDES) -o bin/$(TARGET) $(OBJS) $(LIBS)

# Regra para arquivos C++
%.o: %.cpp
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

# Regra para arquivos C (Necessário para o GLAD, se houver)
%.o: %.c
	$(CC) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

# Limpeza
clean:
	$(RM) $(subst /,\,$(OBJS)) bin\$(TARGET) $(ERR_IGNORE) || $(RM) $(OBJS) bin/$(TARGET)

.PHONY: all clean
