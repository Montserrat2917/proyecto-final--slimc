/* ======================================================================
 *  parser.y  -  Analizador sintáctico y semántico de SlimC (Bison)
 *
 *  Incluye:
 *    - Gramática: #include, #define, const, funciones tipadas, if/else, while
 *    - Recuperación de errores con el token 'error' + yyerrok
 *    - Acciones semánticas: ámbitos, aridad, tipos, constantes, return
 * ====================================================================== */

%code requires {
#include "tabla_simbolos.h"
}

%{
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tabla_simbolos.h"

int  yylex(void);
void yyerror(const char *msg);
extern FILE *yyin;

/* ---------------- Estado semántico global ---------------- */
static const char *cond_ctx = NULL;      /* "if" / "while" mientras se analiza una condición */
static Tipo        cur_ret  = T_VOID;    /* tipo de retorno de la función actual             */
static char        cur_func[MAX_NOMBRE] = "";
static int         hay_main = 0;
static int         contador_bloques = 0;

/* Tras un error sintáctico dentro de una función, la declaración de una variable
 * pudo haberse descartado durante la recuperación. Para no generar errores
 * "no declarada" falsos en cascada, se suprimen hasta el final de esa función. */
static int         sintaxis_rota = 0;

/* Parámetros pendientes de la función que se está declarando */
static char *p_nombre[MAX_PARAMS];
static Tipo  p_tipo[MAX_PARAMS];
static int   p_linea[MAX_PARAMS];
static int   p_count = 0;

/* ---------------- Utilidades de tipos ---------------- */
static int numerico(Tipo t) { return t == T_INT || t == T_DOUBLE; }

/* ¿Se puede asignar un valor de tipo 'origen' a algo de tipo 'destino'?
 *   int    <- int
 *   double <- int, double
 * (double -> int NO es compatible).  T_ERR nunca genera errores nuevos. */
static int compatible(Tipo destino, Tipo origen) {
    if (origen == T_ERR || destino == T_ERR) return 1;
    if (destino == T_DOUBLE) return numerico(origen);
    if (destino == T_INT)    return origen == T_INT;
    return 0;
}

static Tipo tipo_aritmetico(Tipo a, Tipo b, int linea, const char *op) {
    if (a == T_ERR || b == T_ERR) return T_ERR;
    if (!numerico(a) || !numerico(b)) {
        error_sem(linea, "operandos no numéricos para el operador '%s'.", op);
        return T_ERR;
    }
    return (a == T_DOUBLE || b == T_DOUBLE) ? T_DOUBLE : T_INT;
}

/* Operadores relacionales y lógicos: operandos numéricos, resultado int (0/1) */
static Tipo tipo_booleano(Tipo a, Tipo b, int linea, const char *op) {
    if (a == T_ERR || b == T_ERR) return T_ERR;
    if (!numerico(a) || !numerico(b)) {
        error_sem(linea, "operandos no numéricos para el operador '%s'.", op);
        return T_ERR;
    }
    return T_INT;
}

/* ---------------- Variables, asignaciones y declaraciones ---------------- */
static Tipo tipo_variable(const char *nombre, int linea) {
    Simbolo *s = ts_lookup(nombre);
    if (!s) {
        if (sintaxis_rota) return T_ERR;
        if (cond_ctx)
            error_sem(linea, "variable '%s' no declarada en condición '%s'.", nombre, cond_ctx);
        else
            error_sem(linea, "variable '%s' no declarada en el ámbito actual.", nombre);
        return T_ERR;
    }
    if (s->clase == C_FUNC) {
        error_sem(linea, "'%s' es una función y no puede usarse como variable.", nombre);
        return T_ERR;
    }
    return s->tipo;
}

static void asignar(const char *nombre, Tipo t, int linea) {
    Simbolo *s = ts_lookup(nombre);
    if (!s) {
        if (!sintaxis_rota)
            error_sem(linea, "variable '%s' no declarada en el ámbito actual.", nombre);
        return;
    }
    if (s->es_const) {
        error_sem(linea, "no se puede asignar un valor a la constante '%s'.", nombre);
        return;
    }
    if (s->clase == C_FUNC) {
        error_sem(linea, "'%s' es una función y no puede recibir una asignación.", nombre);
        return;
    }
    if (!compatible(s->tipo, t))
        error_sem(linea, "tipo incompatible en la asignación a '%s' (se esperaba '%s', se recibió '%s').",
                  nombre, tipo_str(s->tipo), tipo_str(t));
}

/* Declara una variable / constante local o global.
 * 'tipo_init' = T_ERR significa "sin inicializador" (no se valida). */
static void declarar(const char *nombre, Clase clase, Tipo tipo, int linea, Tipo tipo_init) {
    Simbolo *previo;
    if (!compatible(tipo, tipo_init))
        error_sem(linea, "tipo incompatible en la inicialización de '%s' (se esperaba '%s', se recibió '%s').",
                  nombre, tipo_str(tipo), tipo_str(tipo_init));
    previo = ts_lookup_current(nombre);
    if (previo) {
        error_sem(linea, "'%s' ya está declarado en este ámbito (línea %d).", nombre, previo->linea);
        return;
    }
    ts_insert(nombre, clase, tipo, linea);
}

static void declarar_macro(const char *nombre, Tipo tipo, int linea) {
    Simbolo *previo = ts_lookup_current(nombre);
    if (previo) {
        if (previo->clase == C_MACRO)
            error_sem(linea, "macro '%s' ya definida.", nombre);
        else
            error_sem(linea, "'%s' ya está declarado en este ámbito (línea %d).", nombre, previo->linea);
        return;
    }
    ts_insert(nombre, C_MACRO, tipo, linea);
}

static void incluir_libreria(const char *lib, int linea) {
    /* Al incluir <stdio.h> queda disponible printf (variádica) */
    if (strcmp(lib, "<stdio.h>") == 0 && !ts_lookup_current("printf")) {
        Simbolo *p = ts_insert("printf", C_FUNC, T_INT, linea);
        p->aridad = -1;
    }
}

/* ---------------- Funciones ---------------- */
static void agregar_param(Tipo t, char *nombre, int linea) {
    if (p_count < MAX_PARAMS) {
        p_nombre[p_count] = nombre;
        p_tipo[p_count]   = t;
        p_linea[p_count]  = linea;
        p_count++;
    } else {
        error_sem(linea, "demasiados parámetros (máximo %d).", MAX_PARAMS);
        free(nombre);
    }
}

/* Se invoca justo después de leer el encabezado: registra la función en el
 * ámbito global, abre su ámbito propio y declara los parámetros en él. */
static void iniciar_funcion(Tipo ret, const char *nombre, int linea) {
    Simbolo *previo = ts_lookup_current(nombre);
    int i;
    sintaxis_rota = 0;
    if (previo) {
        error_sem(linea, "'%s' ya está declarado en este ámbito (línea %d).", nombre, previo->linea);
    } else {
        Simbolo *f = ts_insert(nombre, C_FUNC, ret, linea);
        f->aridad = p_count;
        for (i = 0; i < p_count; i++) f->params[i] = p_tipo[i];
    }
    if (strcmp(nombre, "main") == 0) hay_main = 1;

    cur_ret = ret;
    strncpy(cur_func, nombre, MAX_NOMBRE - 1);
    cur_func[MAX_NOMBRE - 1] = '\0';
    contador_bloques = 0;

    ts_push_scope(nombre);
    for (i = 0; i < p_count; i++) {
        if (ts_lookup_current(p_nombre[i]))
            error_sem(p_linea[i], "parámetro '%s' duplicado en la función '%s'.", p_nombre[i], nombre);
        else
            ts_insert(p_nombre[i], C_PARAM, p_tipo[i], p_linea[i]);
        free(p_nombre[i]);
    }
    p_count = 0;
}

static void abrir_bloque(void) {
    char buf[2 * MAX_NOMBRE];
    snprintf(buf, sizeof buf, "%s:bloque%d", cur_func, ++contador_bloques);
    ts_push_scope(buf);
}

/* ---------------- Llamadas ---------------- */
static Tipo verificar_llamada(const char *nombre, ArgList *args, int linea) {
    Simbolo *s = ts_lookup(nombre);
    int i;
    if (!s) {
        if (!sintaxis_rota) error_sem(linea, "función '%s' no declarada.", nombre);
        return T_ERR;
    }
    if (s->clase != C_FUNC) {
        error_sem(linea, "'%s' no es una función.", nombre);
        return T_ERR;
    }
    if (s->aridad < 0) return s->tipo;               /* printf: sin validación */

    if (args->n != s->aridad) {
        error_sem(linea, "la función '%s' espera %d argumento(s), pero recibió %d.",
                  nombre, s->aridad, args->n);
        return s->tipo;
    }
    for (i = 0; i < args->n && i < MAX_ARGS; i++) {
        if (!compatible(s->params[i], args->tipos[i]))
            error_sem(linea, "tipo incompatible en argumento %d de '%s' (se esperaba '%s', se recibió '%s').",
                      i + 1, nombre, tipo_str(s->params[i]), tipo_str(args->tipos[i]));
    }
    return s->tipo;
}

/* ---------------- Condiciones y return ---------------- */
static void fin_condicion(Tipo t, const char *kw, int linea) {
    cond_ctx = NULL;
    if (t != T_ERR && !numerico(t))
        error_sem(linea, "la condición de '%s' debe ser de tipo numérico (int o double).", kw);
}

static void verificar_return(Tipo t, int linea) {
    if (!compatible(cur_ret, t))
        error_sem(linea, "tipo de retorno incompatible en la función '%s' (se esperaba '%s', se recibió '%s').",
                  cur_func, tipo_str(cur_ret), tipo_str(t));
}
%}

%locations
%define parse.error verbose

%union {
    int      ival;
    double   dval;
    char    *sval;
    ArgList *args;
}

/* Los alias entre comillas aparecen en los mensajes de error sintáctico */
%token <sval> ID        "identificador"
%token <sval> MAIN      "main"
%token <sval> LIBNAME   "libreria"
%token INT_LIT          "constante entera"
%token FLOAT_LIT        "constante flotante"
%token STRING_LIT       "cadena"
%token INT              "int"
%token DOUBLE_T         "double"
%token CONST            "const"
%token RETURN           "return"
%token IF               "if"
%token ELSE             "else"
%token WHILE            "while"
%token INCLUDE          "#include"
%token DEFINE           "#define"
%token EQ               "=="
%token NE               "!="
%token LE               "<="
%token GE               ">="
%token AND              "&&"
%token OR               "||"

%type <ival> tipo expr literal_num
%type <sval> nombre_func
%type <args> lista_args_opt lista_args

%destructor { free($$); } <sval>
%destructor { free($$); } <args>

/* Precedencia (de menor a mayor) */
%precedence LOWER_THAN_ELSE
%precedence ELSE
%left OR
%left AND
%left EQ NE
%left '<' '>' LE GE
%left '+' '-'
%left '*' '/'
%precedence '!' UMINUS

%%

/* ====================================================================
 *  PROGRAMA
 * ==================================================================== */
programa
    : lista_global
        {
            if (!hay_main && errores_lexicos == 0 && errores_sintacticos == 0)
                error_sem_global("no se encontró la función 'main'.");
        }
    ;

/* Directivas, constantes y funciones pueden combinarse libremente */
lista_global
    : %empty
    | lista_global elemento_global
    ;

elemento_global
    : directiva_include
    | directiva_define
    | decl_const
    | def_funcion
    | error ';'   { yyerrok; cond_ctx = NULL; }
    | error '}'   { yyerrok; cond_ctx = NULL; }
    ;

/* ====================================================================
 *  PREPROCESADOR
 * ==================================================================== */
directiva_include
    : INCLUDE LIBNAME
        { incluir_libreria($2, @2.first_line); free($2); }
    ;

directiva_define
    : DEFINE ID literal_num
        { declarar_macro($2, (Tipo)$3, @2.first_line); free($2); }
    ;

literal_num
    : INT_LIT           { $$ = T_INT; }
    | FLOAT_LIT         { $$ = T_DOUBLE; }
    | '-' INT_LIT       { $$ = T_INT; }
    | '-' FLOAT_LIT     { $$ = T_DOUBLE; }
    ;

/* ====================================================================
 *  TIPOS Y DECLARACIONES
 * ==================================================================== */
tipo
    : INT       { $$ = T_INT; }
    | DOUBLE_T  { $$ = T_DOUBLE; }
    ;

decl_const
    : CONST tipo ID '=' expr ';'
        { declarar($3, C_CONST, (Tipo)$2, @3.first_line, (Tipo)$5); free($3); }
    | CONST tipo ID '=' error ';'
        { declarar($3, C_CONST, (Tipo)$2, @3.first_line, T_ERR); free($3); yyerrok; }
    ;

decl_var
    : tipo ID ';'
        { declarar($2, C_VAR, (Tipo)$1, @2.first_line, T_ERR); free($2); }
    | tipo ID '=' expr ';'
        { declarar($2, C_VAR, (Tipo)$1, @2.first_line, (Tipo)$4); free($2); }
    | tipo ID '=' error ';'
        { declarar($2, C_VAR, (Tipo)$1, @2.first_line, T_ERR); free($2); yyerrok; }
    ;

/* ====================================================================
 *  FUNCIONES  (incluye main, que es una función como cualquier otra)
 * ==================================================================== */
nombre_func
    : ID    { $$ = $1; }
    | MAIN  { $$ = $1; }
    ;

encabezado
    : tipo nombre_func '(' { p_count = 0; } lista_params_opt ')'
        { iniciar_funcion((Tipo)$1, $2, @2.first_line); free($2); }
    | tipo nombre_func '(' error ')'
        {
            Simbolo *f;
            yyerrok; p_count = 0;
            iniciar_funcion((Tipo)$1, $2, @2.first_line);
            f = ts_lookup($2);
            if (f && f->clase == C_FUNC) f->aridad = -2;   /* aridad desconocida */
            sintaxis_rota = 1;                              /* los parámetros se perdieron */
            free($2);
        }
    ;

def_funcion
    : encabezado '{' lista_sent '}'
        { ts_pop_scope(); cur_ret = T_VOID; cur_func[0] = '\0'; }
    ;

lista_params_opt
    : %empty
    | lista_params
    ;

lista_params
    : param
    | lista_params ',' param
    ;

param
    : tipo ID   { agregar_param((Tipo)$1, $2, @2.first_line); }
    ;

/* ====================================================================
 *  SENTENCIAS
 * ==================================================================== */
lista_sent
    : %empty
    | lista_sent sentencia
    ;

sentencia
    : decl_var
    | decl_const
    | ID '=' expr ';'
        { asignar($1, (Tipo)$3, @1.first_line); free($1); }
    | expr ';'
    | ';'
    | sent_if
    | sent_while
    | RETURN expr ';'
        { verificar_return((Tipo)$2, @1.first_line); }
    | RETURN ';'
        { error_sem(@1.first_line, "la función '%s' debe retornar un valor de tipo '%s'.",
                    cur_func, tipo_str(cur_ret)); }
    | bloque
    | error ';'
        { yyerrok; cond_ctx = NULL; }
    ;

bloque
    : '{' { abrir_bloque(); } lista_sent '}'
        { ts_pop_scope(); }
    ;

/* ---------------- Sentencia selectiva ---------------- */
sent_if
    : IF cond_if sentencia                  %prec LOWER_THAN_ELSE
    | IF cond_if sentencia ELSE sentencia
    ;

cond_if
    : '(' { cond_ctx = "if"; } expr { fin_condicion((Tipo)$3, "if", @3.first_line); } ')'
    | '(' error ')'
        { yyerrok; cond_ctx = NULL; }
    ;

/* ---------------- Sentencia iterativa ---------------- */
sent_while
    : WHILE cond_while sentencia
    ;

cond_while
    : '(' { cond_ctx = "while"; } expr { fin_condicion((Tipo)$3, "while", @3.first_line); } ')'
    | '(' error ')'
        { yyerrok; cond_ctx = NULL; }
    ;

/* ====================================================================
 *  EXPRESIONES  (el valor semántico $$ es el Tipo de la expresión)
 * ==================================================================== */
expr
    : expr OR expr      { $$ = tipo_booleano((Tipo)$1, (Tipo)$3, @2.first_line, "||"); }
    | expr AND expr     { $$ = tipo_booleano((Tipo)$1, (Tipo)$3, @2.first_line, "&&"); }
    | expr EQ expr      { $$ = tipo_booleano((Tipo)$1, (Tipo)$3, @2.first_line, "=="); }
    | expr NE expr      { $$ = tipo_booleano((Tipo)$1, (Tipo)$3, @2.first_line, "!="); }
    | expr '<' expr     { $$ = tipo_booleano((Tipo)$1, (Tipo)$3, @2.first_line, "<"); }
    | expr '>' expr     { $$ = tipo_booleano((Tipo)$1, (Tipo)$3, @2.first_line, ">"); }
    | expr LE expr      { $$ = tipo_booleano((Tipo)$1, (Tipo)$3, @2.first_line, "<="); }
    | expr GE expr      { $$ = tipo_booleano((Tipo)$1, (Tipo)$3, @2.first_line, ">="); }
    | expr '+' expr     { $$ = tipo_aritmetico((Tipo)$1, (Tipo)$3, @2.first_line, "+"); }
    | expr '-' expr     { $$ = tipo_aritmetico((Tipo)$1, (Tipo)$3, @2.first_line, "-"); }
    | expr '*' expr     { $$ = tipo_aritmetico((Tipo)$1, (Tipo)$3, @2.first_line, "*"); }
    | expr '/' expr     { $$ = tipo_aritmetico((Tipo)$1, (Tipo)$3, @2.first_line, "/"); }
    | '!' expr
        { $$ = tipo_booleano((Tipo)$2, T_INT, @1.first_line, "!"); }
    | '-' expr %prec UMINUS
        { $$ = tipo_aritmetico((Tipo)$2, T_INT, @1.first_line, "-"); }
    | '(' expr ')'      { $$ = $2; }
    | INT_LIT           { $$ = T_INT; }
    | FLOAT_LIT         { $$ = T_DOUBLE; }
    | STRING_LIT        { $$ = T_STR; }
    | ID
        { $$ = tipo_variable($1, @1.first_line); free($1); }
    | ID '(' lista_args_opt ')'
        { $$ = verificar_llamada($1, $3, @1.first_line); free($1); free($3); }
    ;

lista_args_opt
    : %empty            { $$ = arglist_nueva(); }
    | lista_args        { $$ = $1; }
    ;

lista_args
    : expr              { $$ = arglist_nueva(); arglist_agregar($$, (Tipo)$1); }
    | lista_args ',' expr
                        { arglist_agregar($1, (Tipo)$3); $$ = $1; }
    ;

%%

/* ======================================================================
 *  Mensajes de error sintáctico en español
 * ====================================================================== */
static char *reemplazar(const char *s, const char *a, const char *b) {
    size_t la = strlen(a), lb = strlen(b), cnt = 0;
    const char *p;
    char *res, *w;
    for (p = s; (p = strstr(p, a)) != NULL; p += la) cnt++;
    res = malloc(strlen(s) + cnt * (lb > la ? lb - la : 0) + 1);
    w = res;
    while (*s) {
        if (strncmp(s, a, la) == 0) { memcpy(w, b, lb); w += lb; s += la; }
        else *w++ = *s++;
    }
    *w = '\0';
    return res;
}

void yyerror(const char *msg) {
    char *t1 = reemplazar(msg, "syntax error, unexpected ", "token inesperado ");
    char *t2 = reemplazar(t1, "syntax error", "error de sintaxis");
    char *t3 = reemplazar(t2, ", expecting ", ", se esperaba ");
    char *t4 = reemplazar(t3, " or ", " o ");
    char *t5 = reemplazar(t4, "end of file", "fin de archivo");
    error_sin(yylloc.first_line, "%s", t5);
    sintaxis_rota = 1;
    free(t1); free(t2); free(t3); free(t4); free(t5);
}

/* ======================================================================
 *  main: abre el archivo, analiza, imprime tabla de símbolos y resumen
 * ====================================================================== */
int main(int argc, char **argv) {
    int total;

    if (argc > 1) {
        yyin = fopen(argv[1], "r");
        if (!yyin) { perror(argv[1]); return 2; }
        printf("=== SlimC Analyzer: %s ===\n", argv[1]);
    } else {
        printf("=== SlimC Analyzer: entrada estándar ===\n\n");
    }

    ts_init();
    yyparse();

    printf("\n=== TABLA DE SÍMBOLOS ===\n");
    ts_print();

    total = errores_lexicos + errores_sintacticos + errores_semanticos;
    printf("\n=== RESUMEN ===\n");
    printf("Errores léxicos:     %d\n", errores_lexicos);
    printf("Errores sintácticos: %d\n", errores_sintacticos);
    printf("Errores semánticos:  %d\n", errores_semanticos);
    printf("Total de errores:    %d\n\n", total);

    if (total == 0) printf("Resultado: ACCEPT - el programa es correcto.\n");
    else            printf("Resultado: REJECT - se encontraron %d error(es).\n", total);

    if (yyin && yyin != stdin) fclose(yyin);
    return total == 0 ? 0 : 1;
}
