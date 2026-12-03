/* ======================================================================
 *  tabla_simbolos.c  -  Implementación de la tabla de símbolos de SlimC
 * ====================================================================== */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "tabla_simbolos.h"

#define MAX_DEPTH 64

int errores_lexicos     = 0;
int errores_sintacticos = 0;
int errores_semanticos  = 0;

/* ------------------------------------------------------------------ */
/*  Reporte de errores                                                */
/* ------------------------------------------------------------------ */
void error_lex(int linea, const char *fmt, ...) {
    va_list ap;
    printf("Error léxico en línea %d: ", linea);
    va_start(ap, fmt); vprintf(fmt, ap); va_end(ap);
    printf("\n");
    errores_lexicos++;
}

void error_sin(int linea, const char *fmt, ...) {
    va_list ap;
    printf("Error sintáctico en línea %d: ", linea);
    va_start(ap, fmt); vprintf(fmt, ap); va_end(ap);
    printf("\n");
    errores_sintacticos++;
}

void error_sem(int linea, const char *fmt, ...) {
    va_list ap;
    printf("Error semántico en línea %d: ", linea);
    va_start(ap, fmt); vprintf(fmt, ap); va_end(ap);
    printf("\n");
    errores_semanticos++;
}

void error_sem_global(const char *fmt, ...) {
    va_list ap;
    printf("Error semántico: ");
    va_start(ap, fmt); vprintf(fmt, ap); va_end(ap);
    printf("\n");
    errores_semanticos++;
}

/* ------------------------------------------------------------------ */
/*  Tabla de símbolos (lista enlazada + pila de ámbitos)              */
/* ------------------------------------------------------------------ */
static Simbolo *cabeza = NULL, *cola = NULL;

static int  pila_id[MAX_DEPTH];
static char pila_nombre[MAX_DEPTH][2 * MAX_NOMBRE];
static int  tope = -1;
static int  contador_ambitos = 0;

void ts_init(void) {
    tope = -1;
    contador_ambitos = 0;
    ts_push_scope("global");
}

void ts_push_scope(const char *nombre) {
    if (tope + 1 >= MAX_DEPTH) {
        fprintf(stderr, "Error interno: demasiados ámbitos anidados.\n");
        exit(2);
    }
    tope++;
    pila_id[tope] = contador_ambitos++;
    strncpy(pila_nombre[tope], nombre, sizeof(pila_nombre[tope]) - 1);
    pila_nombre[tope][sizeof(pila_nombre[tope]) - 1] = '\0';
}

void ts_pop_scope(void) {
    if (tope > 0) tope--;       /* el ámbito global nunca se cierra */
}

Simbolo *ts_lookup_current(const char *nombre) {
    Simbolo *s;
    for (s = cabeza; s; s = s->sig)
        if (s->scope_id == pila_id[tope] && strcmp(s->nombre, nombre) == 0)
            return s;
    return NULL;
}

Simbolo *ts_lookup(const char *nombre) {
    int d;
    Simbolo *s;
    for (d = tope; d >= 0; d--)
        for (s = cabeza; s; s = s->sig)
            if (s->scope_id == pila_id[d] && strcmp(s->nombre, nombre) == 0)
                return s;
    return NULL;
}

Simbolo *ts_insert(const char *nombre, Clase clase, Tipo tipo, int linea) {
    Simbolo *s = calloc(1, sizeof(Simbolo));
    strncpy(s->nombre, nombre, MAX_NOMBRE - 1);
    s->clase    = clase;
    s->tipo     = tipo;
    s->aridad   = 0;
    s->es_const = (clase == C_CONST || clase == C_MACRO);
    s->scope_id = pila_id[tope];
    strncpy(s->ambito, pila_nombre[tope], sizeof(s->ambito) - 1);
    s->linea    = linea;
    s->sig      = NULL;
    if (cola) cola->sig = s; else cabeza = s;
    cola = s;
    return s;
}

const char *tipo_str(Tipo t) {
    switch (t) {
        case T_INT:    return "int";
        case T_DOUBLE: return "double";
        case T_STR:    return "cadena";
        case T_VOID:   return "void";
        default:       return "error";
    }
}

static const char *clase_str(Clase c) {
    switch (c) {
        case C_VAR:   return "variable";
        case C_CONST: return "constante";
        case C_MACRO: return "macro";
        case C_FUNC:  return "funcion";
        case C_PARAM: return "parametro";
    }
    return "?";
}

void ts_print(void) {
    Simbolo *s;
    char extra[48];
    printf("%-14s %-11s %-8s %-21s %-16s %s\n",   /* 21: "Ámbito" ocupa 1 byte extra */
           "Nombre", "Clase", "Tipo", "Ámbito", "Aridad/Const", "Línea");
    printf("---------------------------------------------------------------------------\n");
    for (s = cabeza; s; s = s->sig) {
        if (s->clase == C_FUNC) {
            if (s->aridad == -1)     snprintf(extra, sizeof extra, "aridad=variable");
            else if (s->aridad < 0)  snprintf(extra, sizeof extra, "aridad=desconocida");
            else               snprintf(extra, sizeof extra, "aridad=%d", s->aridad);
        } else if (s->es_const) {
            snprintf(extra, sizeof extra, "const");
        } else {
            snprintf(extra, sizeof extra, "-");
        }
        printf("%-14s %-11s %-8s %-20s %-16s %d\n",
               s->nombre, clase_str(s->clase), tipo_str(s->tipo),
               s->ambito, extra, s->linea);
    }
}

/* ------------------------------------------------------------------ */
/*  Lista de argumentos                                               */
/* ------------------------------------------------------------------ */
ArgList *arglist_nueva(void) {
    return calloc(1, sizeof(ArgList));
}

void arglist_agregar(ArgList *l, Tipo t) {
    if (l->n < MAX_ARGS) l->tipos[l->n] = t;
    l->n++;                      /* se sigue contando aunque exceda MAX_ARGS */
}
