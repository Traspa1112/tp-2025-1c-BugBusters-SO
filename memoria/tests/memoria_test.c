#include <memoria.h>
#include <swap.h>
#include <configuracion.h>
#include <cspecs/cspec.h>
#include <stdio.h>
#include <string.h>
#include <utils/int.h>

context (memory_tests) {
    describe("kernel") {
        before {
            inicializar();
            inicializar_configuracion();
            inicializar_memoria();
            inicializar_swap();
        } end

        after {
            finalizar_memoria();
            finalizar_swap();
        } end

        it("Crear proceso") {
            should_int(crear_proceso(0U, "pepe.txt", 4096U)) be equal to(1);
        } end

        it("Intentar crear proceso sin memoria suficiente") {
            should_int(crear_proceso(0U, "pepe.txt", 50000U)) be equal to(0);
        } end

        it("Crear proceso y destruirlo") {
            should_int(crear_proceso(0U, "pepe.txt", 4U)) be equal to(1);
            should_int(frames_disponibles) be equal to(63);
            liberar_proceso(int_a_cadena(0U), liberar_proceso_memoria);
            should_ptr(dictionary_get(procesos, "0")) be equal to(NULL);
            should_int(frames_disponibles) be equal to(64);
        } end

        it("Crear proceso, suspender y dessuspender proceso") {
            should_int(crear_proceso(0U, "pepe.txt", 4)) be equal to(1);
            enviar_proceso_a_swap(0U);
            should_int(((t_proceso *) dictionary_get(procesos, "0"))->esta_en_memoria) be equal to(0);
            should_int(recuperar_proceso_de_swap(0U)) be equal to(1);
            should_int(((t_proceso *) dictionary_get(procesos, "0"))->esta_en_memoria) be equal to(1);
        } end

        it("Crear proceso, suspender y destruirlo") {
            should_int(crear_proceso(0U, "pepe.txt", 4)) be equal to(1);
            enviar_proceso_a_swap(0U);
            should_int(((t_proceso *) dictionary_get(procesos, "0"))->esta_en_memoria) be equal to(0);
            liberar_proceso(int_a_cadena(0U), liberar_proceso_swap);
            should_ptr(dictionary_get(procesos, "0")) be equal to(NULL);
            should_int(frames_disponibles) be equal to(64);
        } end

        it("Crear proceso, suspender e intentar dessuspender proceso sin suficiente memoria") {
            should_int(crear_proceso(0U, "pepe.txt", 4000U)) be equal to(1);
            enviar_proceso_a_swap(0U);
            should_int(((t_proceso *) dictionary_get(procesos, "0"))->esta_en_memoria) be equal to(0);
            should_int(crear_proceso(1U, "pepe.txt", 4000U)) be equal to(1);
            should_int(recuperar_proceso_de_swap(0U)) be equal to(0);
            should_int(((t_proceso *) dictionary_get(procesos, "0"))->esta_en_memoria) be equal to(0);
        } end

        it("Crear proceso y pedir dump") {
            should_int(crear_proceso(0U, "pepe.txt", 4)) be equal to(1);
            hacer_memory_dump_proceso(0U);
            should_ptr(dictionary_get(procesos, "0")) not be equal to(NULL);
        } end
    } end
    describe("cpu") {
        before {
            inicializar();
            inicializar_configuracion();
            inicializar_memoria();
            inicializar_swap();
            crear_proceso(0U, "pepe.txt", 400U);
        } end

        after {
            finalizar_memoria();
            finalizar_swap();
        } end

        it("Solicitar nueva instrucción"){
            should_int(((t_proceso *) dictionary_get(procesos, "0"))->cantidad_instrucciones) be equal to(8);
            should_string(recuperar_instruccion(0U, 0U)) be equal to("NOOP");
            should_string(recuperar_instruccion(0U, 1U)) be equal to("WRITE 0 EJEMPLO_DE_ENUNCIADO");
            should_string(recuperar_instruccion(0U, 7U)) be equal to("EXIT");
        } end

        it("Solicitar acceso a tabla"){
            uint32_t aux[3] = {0,1,1};
            should_int(recuperar_frame(0U, aux)) be equal to(5);
        } end

        it("Escribir y leer espacio usuario"){
            escritura_memoria_usuario(0U, 0U, 10U, "AB", 2U);
            char * aux = (char*)lectura_memoria_usuario(0U, 0U, 10U, 2U);
            should_char(*aux) be equal to('A');
            should_char(*(aux+1)) be equal to('B');
        } end

        it("Escribir y leer pagina completa"){
            escritura_memoria_usuario(0U, 0U, 0U, "mbOsivbNasok4hi6ezQaqjgEtMgr2d966RqOxbQ3zMDDBhlNnfFmkiB7i3lqUQ6C", 64);
            should_string((char*)lectura_memoria_usuario(0U, 0U, 0U, 64U)) be equal to("mbOsivbNasok4hi6ezQaqjgEtMgr2d966RqOxbQ3zMDDBhlNnfFmkiB7i3lqUQ6C");
        } end
    } end
    describe("Integracion"){
        before {
            inicializar();
            inicializar_configuracion();
            inicializar_memoria();
            inicializar_swap();
        } end

        after {
            finalizar_memoria();
            finalizar_swap();
        } end

        it("Flujo con todas las funcionalidades") {
            //Creo
            should_int(crear_proceso(0U, "pepe.txt", 4000U)) be equal to(1);

            //Instrucciones
            should_string(recuperar_instruccion(0U, 0U)) be equal to("NOOP");
            should_string(recuperar_instruccion(0U, 1U)) be equal to("WRITE 0 EJEMPLO_DE_ENUNCIADO");
            should_string(recuperar_instruccion(0U, 7U)) be equal to("EXIT");

            //Frames
            uint32_t aux[3] = {0,0,0};
            should_int(recuperar_frame(0U, aux)) be equal to(0U);

            //Escritura//Lectura
            escritura_memoria_usuario(0U, 0U, 16U, "A", 2U);
            should_char(*((char*)lectura_memoria_usuario(0U, 0U, 16U, 2U))) be equal to('A');

            //Suspender/Des-suspender
            should_int(enviar_proceso_a_swap(0U)) be equal to(1);
            should_int(((t_proceso *) dictionary_get(procesos, "0"))->esta_en_memoria) be equal to(0);

            //Creo 2do proceso mientras esta suspendido
            should_int(crear_proceso(1U, "pepe.txt", 10U)) be equal to(1);
            should_int(recuperar_frame(1U, aux)) be equal to(0U);
            escritura_memoria_usuario(1U, 0U, 16U, "C", 2U);
            should_char(*((char*)lectura_memoria_usuario(1U, 0U, 16U, 2U))) be equal to('C');

            should_int(recuperar_proceso_de_swap(0U)) be equal to(1);
            should_int(((t_proceso *) dictionary_get(procesos, "0"))->esta_en_memoria) be equal to(1);
            should_int(recuperar_frame(0U, aux)) be equal to(1U);
            should_char(*((char*)lectura_memoria_usuario(0U, 1U, 16U, 2U))) be equal to('A');

            //Escritura/Lectura pag completa
            escritura_memoria_usuario(0U, 2U, 0U, "mbOsivbNasok4hi6ezQaqjgEtMgr2d966RqOxbQ3zMDDBhlNnfFmkiB7i3lqUQ6C", 64);
            should_string((char*)lectura_memoria_usuario(0U, 2U, 0U, 64U)) be equal to("mbOsivbNasok4hi6ezQaqjgEtMgr2d966RqOxbQ3zMDDBhlNnfFmkiB7i3lqUQ6C");
            should_char(*((char*)lectura_memoria_usuario(0U, 1U, 16U, 2U))) be equal to('A');

            should_char(*((char*)lectura_memoria_usuario(1U, 0U, 16U, 2U))) be equal to('C');

            //Dump
            hacer_memory_dump_proceso(0U);
            should_ptr(dictionary_get(procesos, "0")) not be equal to(NULL);
            hacer_memory_dump_proceso(1U);
            should_ptr(dictionary_get(procesos, "1")) not be equal to(NULL);

            //Liberacion
            liberar_proceso(int_a_cadena(0U), liberar_proceso_memoria);
            should_ptr(dictionary_get(procesos, "0")) be equal to(NULL);
            should_int(frames_disponibles) be equal to(63);

            liberar_proceso(int_a_cadena(1U), liberar_proceso_memoria);
            should_ptr(dictionary_get(procesos, "1")) be equal to(NULL);
            should_int(frames_disponibles) be equal to(64);
        } end
    } end
}