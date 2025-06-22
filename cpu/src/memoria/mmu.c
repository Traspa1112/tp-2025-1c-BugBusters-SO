#include <memoria/mmu.h>

char * obtener_direccion_fisica(int pid, char * direccion_logica){
    if(tamanio_pagina_tlb == 0){
        log_trace(logger, "La MMU esta deshabilitada.");
        return direccion;
    }

    int direccion_logica_int = atoi(direccion_logica);

    int pagina = floor(direccion_logica_int / tamanio_pagina_tlb);
    int frame = traducir_pagina_a_marco(pid, pagina);
    int desplazamiento = direccion_logica_int % tamanio_pagina_tlb;

    for(int id_nivel = 1; id_nivel <= cantidad_niveles_tlb; id_nivel++){
        int divisor = pow(cantidad_entradas_tlb, cantidad_niveles_tlb - id_nivel);
        int entrada_nivel_x = floor(pagina / cantidad_entradas_tlb) % cantidad_entradas_tlb;
    }

    int direccion_fisica = frame * tamanio_pagina_tlb + desplazamiento;

    char * direccion_fisica_char = int_a_cadena(direccion_fisica);
    
    return direccion_fisica;
}