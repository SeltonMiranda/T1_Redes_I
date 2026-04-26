# 📘 Guia de Desenvolvimento

Este documento define algumas regras para o desenvolvimento do projeto. Algumas regras podem mudar!

## ‼️ Memória

* **EVITE** usar alocação dinâmica de memória. Quando souber **exatamente** a
 quantidade de "itens", opte pela alocação estática.
* Na maioria dos casos, mesmo que a quantidade alocada para uma estrutura seja muito grande, a call stack do programa consegue suportar (geralmente o programa utiliza uma call stack de 8 MB).
* Para estruturas extremamente grandes, é melhor usar alocação dinâmica.

```c
#define NUM_INTS (1000)

int* array = (int*)malloc(sizeof(int) * NUM_INTS); ❌
int  array[NUM_INTS] = {0}; ✅
```

---

## 🔒 Regras de segurança

* SEMPRE, se possível, inicializar as variáveis.

```c
int* ptr = NULL;
int my_variable = 0;
MyStruct s = {0};
```

---

## 📏 Formatação

* Todo código DEVE ser formatado com `clang-format`.
* Rodar antes de todo commit (de preferência, crie um git hook).
* Use o script abaixo (crie um arquivo com nome **pre-commit** em .git/hooks/).
```bash
#!/bin/sh
# Formata arquivos C/C++ usando .clang-format antes do commit

# Lista arquivos staged (.c, .cpp, .h)
FILES=$(git diff --cached --name-only --diff-filter=ACM | grep -E "\.(c|cpp|h|cc|cxx)$")

if [ -n "$FILES" ]; then
    echo "Formatando arquivos com clang-format..."
    for FILE in $FILES; do
        clang-format -i "$FILE"
        git add "$FILE" # Adiciona as correções ao commit
    done
fi

```
---

## 🔢 Tipos (types.h)

* Sempre usar os tipos definidos em types.h.
* Evita dependência de arquitetura (32/64 bits).
* Exemplo:
```c
u32 number = 42;
for (isize i = 0; i < n; i++) {
  ...
}
```
 * **Importante**: char*/uchar* e u8* não são intercambiáveis. Use char*/uchar* para strings e u8* para buffers que precisam ser lidos byte à byte.
 * Ressalva: Normalmente usa-se usize/isize para tamanho/capacidade de alguma estrutura ou iterar pela quantidade de alguma estrutura.
---

## 📦 Inclusão de headers

### Ordem obrigatória:

```c
#include "meu_header.h" // arquivos de projetos sempre acima de bibliotecas do sistema

#include <stdio.h>
#include <stdlib.h>
```
---

## 🏷️ Nomenclatura

### Variáveis e funções

```c
int total_count;
void calculate_sum(void);
```

* snake_case

### Structs

```c
typedef struct my_struct_t {
    int x;
    int y;
} my_struct_t;
```

* snake_case
* "_t" ao final do nome da struct.

### Arquivos

```
user_service.c
user_service.h
```

* snake_case

---

### Defines

```c
#define MAX_BUFFER_SIZE (1024)
#define SQUARE(x)  ((x) * (x))
```

* Sempre usar parênteses para números e argumentos.

---

## 🌿 Git

### Commits:

```
add: adiciona funcionalidade
fix: corrige bug
refactor: melhora código
```

---

## 🔁 Ordem dentro dos arquivos .c
1. includes
2. defines
3. typedefs
4. funções estaticas
5. funções públicas

---

## 🔐 Uso de static

* Tudo que não for público -> static no ".c".


