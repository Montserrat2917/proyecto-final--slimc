# SlimC Analyzer – Actividad Integradora Final

Integrantes:
Kimberly Suarez.
Pedro Jimenez.
Montserrat Sanchez.

Front-end de un compilador ligero para un subconjunto de C (análisis léxico,
sintáctico y semántico) construido con **Flex** y **Bison**.

## Compilar y ejecutar

```bash
# Ubuntu/Debian/WSL:  sudo apt install flex bison gcc make
# macOS:              brew install flex bison   (usar el bison de brew)
make            # genera el ejecutable ./slimc
make test       # corre los tres casos de prueba
./slimc correcto.c
./slimc errores.c
```

Sin `make`:
```bash
bison -d parser.y && flex lexer.l && gcc -o slimc parser.tab.c lex.yy.c tabla_simbolos.c
```

## Archivos

| Archivo | Contenido |
|---|---|
| `lexer.l` | Tokens, directivas, flotantes, cadenas, operadores relacionales/lógicos, comentarios `//` y `/* */`, errores léxicos |
| `parser.y` | Gramática, recuperación de errores (`error` + `yyerrok`) y acciones semánticas |
| `tabla_simbolos.h/.c` | Tabla de símbolos con ámbitos, contadores y funciones de reporte de errores |
| `correcto.c` | Programa válido (resultado: `ACCEPT`) |
| `errores.c` | Programa con los 7 errores semánticos esperados |
| `errores_lexsin.c` | Extra: errores léxicos y sintácticos para demostrar la recuperación |

## Decisiones de diseño

* **Ámbitos**: pila de ámbitos (global → función → bloques `{}`); cada símbolo guarda el nombre de su ámbito.
* **Tipos**: cada expresión devuelve su tipo (`int`, `double`, cadena o error). `int` se acepta donde se espera `double`, pero **no** al revés.
* **Constantes y macros**: se guardan con la bandera `es_const`; cualquier asignación posterior es error.
* **Ubicación de errores**: se usa `%locations`; el lexer guarda `yylineno` en `yylloc` para que cada error use la línea exacta del token.
* **Anti-cascada**: el tipo especial `T_ERR` evita errores en cadena; tras un error sintáctico en una función se omiten los avisos de "variable no declarada" (la declaración pudo descartarse en la recuperación).
* `printf` se registra al leer `#include <stdio.h>` como función variádica.
* Los numerales de línea de `errores.c` coinciden con los del enunciado (hay una línea en blanco tras el segundo `#define` y otra tras el `printf`).
