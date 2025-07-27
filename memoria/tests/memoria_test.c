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
            should_int(crear_proceso(1U, "pepe.txt", 4096U)) be equal to(1);
            should_int(crear_proceso(2U, "pepe.txt", 4096U)) be equal to(0);
        } end

        it("Crear proceso y destruirlo") {
            should_int(crear_proceso(0U, "pepe.txt", 4U)) be equal to(1);
            should_int(frames_disponibles) be equal to(63);
            should_int(liberar_proceso(dictionary_get(procesos, "0"), liberar_proceso_memoria)) be equal to(1);
            dictionary_remove(procesos, "0");
            should_ptr(dictionary_get(procesos, "0")) be equal to(NULL);
            should_int(frames_disponibles) be equal to(64);
        } end

        it("Crear proceso, suspender y dessuspender proceso") {
            should_int(crear_proceso(0U, "pepe.txt", 4)) be equal to(1);
            should_int(enviar_proceso_a_swap(0U)) be equal to(1);
            should_int(((t_proceso *) dictionary_get(procesos, "0"))->esta_en_memoria) be equal to(0);
            should_int(recuperar_proceso_de_swap(0U)) be equal to(1);
            should_int(((t_proceso *) dictionary_get(procesos, "0"))->esta_en_memoria) be equal to(1);
        } end

        it("Crear proceso, suspender y destruirlo") {
            should_int(crear_proceso(0U, "pepe.txt", 4)) be equal to(1);
            should_int(enviar_proceso_a_swap(0U)) be equal to(1);
            should_int(((t_proceso *) dictionary_get(procesos, "0"))->esta_en_memoria) be equal to(0);
            should_int(liberar_proceso(dictionary_get(procesos, "0"), liberar_proceso_swap)) be equal to(1);
            dictionary_remove(procesos, "0");
            should_ptr(dictionary_get(procesos, "0")) be equal to(NULL);
            should_int(frames_disponibles) be equal to(64);
        } end

        it("Crear proceso, suspender e intentar dessuspender proceso sin suficiente memoria") {
            should_int(crear_proceso(0U, "pepe.txt", 4000U)) be equal to(1);
            should_int(enviar_proceso_a_swap(0U)) be equal to(1);
            should_int(((t_proceso *) dictionary_get(procesos, "0"))->esta_en_memoria) be equal to(0);
            should_int(crear_proceso(1U, "pepe.txt", 4000U)) be equal to(1);
            should_int(recuperar_proceso_de_swap(0U)) be equal to(0);
            should_int(((t_proceso *) dictionary_get(procesos, "0"))->esta_en_memoria) be equal to(0);
        } end

        it("Crear proceso y pedir dump") {
            should_int(crear_proceso(0U, "pepe.txt", 4)) be equal to(1);
            should_int(hacer_memory_dump_proceso(0U)) be equal to(1);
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
            char * instruccion;
            should_int(recuperar_instruccion(0U, 0U, &instruccion))  be equal to(1);
            should_string(instruccion) be equal to("NOOP");
            should_int(recuperar_instruccion(0U, 1U, &instruccion)) be equal to(1);
            should_string(instruccion) be equal to("WRITE 0 EJEMPLO_DE_ENUNCIADO");
            should_int(recuperar_instruccion(0U, 7U, &instruccion)) be equal to(1);
            should_string(instruccion) be equal to("EXIT");
        } end

        it("Solicitar acceso a tabla"){
            uint32_t aux[3] = {0,1,1};
            uint32_t frame;
            should_int(recuperar_frame(0U, aux, &frame)) be equal to(1);
            should_int(frame) be equal to(5);
        } end

        it("Escribir y leer espacio usuario"){
            should_int(escritura_memoria_usuario(0U, 0U, 10U, "AB", 2U)) be equal to(1);
            void * lectura = malloc(3);
            should_int(lectura_memoria_usuario(0U, 0U, 10U, 2U, &lectura)) be equal to(1);
            ((char*)lectura)[2] = '\0';
            should_string((char*)lectura) be equal to("AB");
            free(lectura);
        } end

        it("Escribir y leer pagina completa"){
            should_int(escritura_memoria_usuario(0U, 0U, 0U, "mbOsivbNasok4hi6ezQaqjgEtMgr2d966RqOxbQ3zMDDBhlNnfFmkiB7i3lqUQ6C", 64)) be equal to(1);
            void * lectura = malloc(65);
            should_int(lectura_memoria_usuario(0U, 0U, 0U, 64U, &lectura)) be equal to(1);
            ((char*)lectura)[64] = '\0';
            should_string((char*)lectura) be equal to("mbOsivbNasok4hi6ezQaqjgEtMgr2d966RqOxbQ3zMDDBhlNnfFmkiB7i3lqUQ6C");
            free(lectura);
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
            char * instruccion;
            should_int(recuperar_instruccion(0U, 0U, &instruccion))  be equal to(1);
            should_string(instruccion) be equal to("NOOP");
            should_int(recuperar_instruccion(0U, 1U, &instruccion)) be equal to(1);
            should_string(instruccion) be equal to("WRITE 0 EJEMPLO_DE_ENUNCIADO");
            should_int(recuperar_instruccion(0U, 7U, &instruccion)) be equal to(1);
            should_string(instruccion) be equal to("EXIT");

            //Frames
            uint32_t aux[3] = {0,0,0};
            uint32_t frame;
            should_int(recuperar_frame(0U, aux, &frame)) be equal to(1);
            should_int(frame) be equal to(0);

            //Escritura//Lectura
            should_int(escritura_memoria_usuario(0U, 0U, 10U, "AB", 2U)) be equal to(1);
            void * lectura = malloc(3);
            should_int(lectura_memoria_usuario(0U, 0U, 10U, 2U, &lectura)) be equal to(1);
            ((char*)lectura)[2] = '\0';
            should_string((char*)lectura) be equal to("AB");
            free(lectura);

            //Suspender/Des-suspender
            should_int(enviar_proceso_a_swap(0U)) be equal to(1);
            should_int(((t_proceso *) dictionary_get(procesos, "0"))->esta_en_memoria) be equal to(0);

            //Creo 2do proceso mientras esta suspendido
            should_int(crear_proceso(1U, "pepe.txt", 10U)) be equal to(1);
            should_int(recuperar_frame(1U, aux, &frame)) be equal to(1);
            should_int(frame) be equal to(0);
            should_int(escritura_memoria_usuario(1U, 0U, 16U, "CD", 2U)) be equal to(1);
            lectura = malloc(3);
            should_int(lectura_memoria_usuario(1U, 0U, 16U, 2U, &lectura)) be equal to(1);
            ((char*)lectura)[2] = '\0';
            should_string((char*)lectura) be equal to("CD");
            free(lectura);

            should_int(recuperar_proceso_de_swap(0U)) be equal to(1);
            should_int(((t_proceso *) dictionary_get(procesos, "0"))->esta_en_memoria) be equal to(1);
            should_int(recuperar_frame(0U, aux, &frame)) be equal to(1);
            should_int(frame) be equal to(1);
            lectura = malloc(3);
            should_int(lectura_memoria_usuario(0U, 0U, 10U, 2U, &lectura)) be equal to(1);
            ((char*)lectura)[2] = '\0';
            should_string((char*)lectura) be equal to("AB");
            free(lectura);

            //Escritura/Lectura pag completa
            should_int(escritura_memoria_usuario(0U, 2U, 0U, "mbOsivbNasok4hi6ezQaqjgEtMgr2d966RqOxbQ3zMDDBhlNnfFmkiB7i3lqUQ6C", 64)) be equal to(1);
            lectura = malloc(65);
            should_int(lectura_memoria_usuario(0U, 2U, 0U, 64U, &lectura)) be equal to(1);
            ((char*)lectura)[64] = '\0';
            should_string((char*)lectura) be equal to("mbOsivbNasok4hi6ezQaqjgEtMgr2d966RqOxbQ3zMDDBhlNnfFmkiB7i3lqUQ6C");
            free(lectura);
            lectura = malloc(3);
            should_int(lectura_memoria_usuario(0U, 1U, 10U, 2U, &lectura)) be equal to(1);
            ((char*)lectura)[2] = '\0';
            should_string((char*)lectura) be equal to("AB");
            free(lectura);

            lectura = malloc(3);
            should_int(lectura_memoria_usuario(1U, 0U, 16U, 2U, &lectura)) be equal to(1);
            ((char*)lectura)[2] = '\0';
            should_string((char*)lectura) be equal to("CD");
            free(lectura);

            //Dump
            should_int(hacer_memory_dump_proceso(0U)) be equal to(1);
            should_ptr(dictionary_get(procesos, "0")) not be equal to(NULL);
            should_int(hacer_memory_dump_proceso(1U)) be equal to(1);
            should_ptr(dictionary_get(procesos, "1")) not be equal to(NULL);

            //Liberacion
            should_int(liberar_proceso(dictionary_get(procesos, "0"), liberar_proceso_memoria)) be equal to(1);
            dictionary_remove(procesos, "0");
            should_ptr(dictionary_get(procesos, "0")) be equal to(NULL);
            should_int(frames_disponibles) be equal to(63);

            should_int(liberar_proceso(dictionary_get(procesos, "1"), liberar_proceso_memoria)) be equal to(1);
            dictionary_remove(procesos, "1");
            should_ptr(dictionary_get(procesos, "1")) be equal to(NULL);
            should_int(frames_disponibles) be equal to(64);
        } end
    } end
}