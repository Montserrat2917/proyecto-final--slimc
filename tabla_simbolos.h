/* ======================================================================
 *  tabla_simbolos.h  -  Tabla de símbolos y utilidades de error de SlimC
 * ====================================================================== */
#ifndef TABLA_SIMBOLOS_H
#define TABLA_SIMBOLOS_H

#define MAX_PARAMS 16
#define MAX_ARGS   16
#define MAX_NOMBRE 64

/* Tipos de dato del lenguaje.
 * T_STR  : literal de cadena (solo válido como argumento de printf)
 * T_VOID : "sin tipo" (por ejemplo fuera de una función)
 * T_ERR  : tipo desconocido por un error previo (evita errores en cascada) */
typedef enum { T_INT, T_DOUBLE, T_STR, T_VOID, T_ERR } Tipo;

/* Clase / categoría del símbolo */
typedef enum { C_VAR, C_CONST, C_MACRO, C_FUNC, C_PARAM } Clase;

typedef struct Simbolo {
    char   nombre[MAX_NOMBRE];
    Clase  clase;
    Tipo   tipo;                 /* tipo de la variable o de retorno de la función */
    int    aridad;               /* nº de parámetros (-1 = variádica, -2 = desconocida) */
    Tipo   params[MAX_PARAMS];   /* tipos de los parámetros (solo funciones)       */
    int    es_const;             /* 1 si es const o macro (inmutable)              */
    int    scope_id;             /* identificador único del ámbito                 */
    char   ambito[2 * MAX_NOMBRE]; /* nombre legible del ámbito                    */
    int    linea;                /* línea de declaración                           */
    struct Simbolo *sig;
} Simbolo;

/* Lista de tipos de argumentos de una llamada a función */
typedef struct {
    int  n;
    Tipo tipos[MAX_ARGS];
} ArgList;

/* ---- Contadores de errores ---- */
extern int errores_lexicos;
extern int errores_sintacticos;
extern int errores_semanticos;

void error_lex(int linea, const char *fmt, ...);
void error_sin(int linea, const char *fmt, ...);
void error_sem(int linea, const char *fmt, ...);
void error_sem_global(const char *fmt, ...);   /* error semántico sin línea */

/* ---- Tabla de símbolos ---- */
void     ts_init(void);
void     ts_push_scope(const char *nombre);
void     ts_pop_scope(void);
Simbolo *ts_lookup(const char *nombre);          /* busca en todos los ámbitos visibles */
Simbolo *ts_lookup_current(const char *nombre);  /* busca solo en el ámbito actual      */
Simbolo *ts_insert(const char *nombre, Clase clase, Tipo tipo, int linea);
void     ts_print(void);

const char *tipo_str(Tipo t);

/* ---- Lista de argumentos ---- */
ArgList *arglist_nueva(void);
void     arglist_agregar(ArgList *l, Tipo t);

#endif
