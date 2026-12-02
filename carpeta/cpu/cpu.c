#include <stdio.h>
#include "cpu.h"
#include "../memoria/memoria.h"

typedef void (*Instruccion)(void);

Instruccion tabla_funciones[32];

void instruccion_invalida(void){
    printf("Error: Instruccion no registrada (OPC: %02X)\n", registros[OPC]);
    registros[IP] = 0xFFFFFFFF;
}

void inicializar_tabla_funciones(){
    for(int i = 0; i < 32; i++){
        tabla_funciones[i] = instruccion_invalida;
    }

    tabla_funciones[0x10] = MOV;
    tabla_funciones[0x11] = ADD;
    tabla_funciones[0x12] = SUB;
    tabla_funciones[0x13] = MUL;
    tabla_funciones[0x14] = DIV;
    tabla_funciones[0x15] = CMP;
    tabla_funciones[0x16] = AND;
    tabla_funciones[0x17] = OR;
    tabla_funciones[0x18] = XOR;
    tabla_funciones[0x19] = SWAP;
    tabla_funciones[0x1A] = SHL;
    tabla_funciones[0x1B] = SHR;
    tabla_funciones[0x1C] = SAR;
    tabla_funciones[0x1D] = LDL;
    tabla_funciones[0x1E] = LDH;
    tabla_funciones[0x1F] = RND;
    tabla_funciones[0x00] = SYS;
    tabla_funciones[0x01] = JMP;
    tabla_funciones[0x02] = JP;
    tabla_funciones[0x03] = JN;
    tabla_funciones[0x04] = JZ;
    tabla_funciones[0x05] = JC;
    tabla_funciones[0x06] = JV;
    tabla_funciones[0x07] = JNP;
    tabla_funciones[0x08] = JNN;
    tabla_funciones[0x09] = JNZ;
    tabla_funciones[0x0A] = NOT;
    if(version == 2){
        tabla_funciones[0x0B] = PUSH;
        tabla_funciones[0x0C] = POP;
        tabla_funciones[0x0D] = CALL;
        tabla_funciones[0x0E] = RET;
    }
    tabla_funciones[0x0F] = STOP;



}

dword registros[32] = {0};
int pausa_interactiva = 0;

void inicializar_registros(dword entry_point){
    if(version == 2){
        for(int i = 0; i < 32; i++) {
            if (i != CS && i != DS && i != ES && i != SS && i != KS && i != PS && i != SP) {
                registros[i] = 0;
            }
        }

        if (registros[CS] != 0xFFFFFFFF) {
            registros[IP] = registros[CS] + entry_point;
        } else {
            registros[IP] = 0xFFFFFFFF;
        }

        printf("--- Procesador Inicializado ---\n");
        printf("Segmentos -> PS: %08X | KS: %08X | CS: %08X | DS: %08X | ES: %08X | SS: %08X\n", registros[PS], registros[KS], registros[CS], registros[DS], registros[ES], registros[SS]);
        printf("Punteros  -> IP: %08X | SP: %08X\n", registros[IP], registros[SP]);
        printf("-------------------------------\n");
    }else if(version == 1){
        for(int i = 0; i < 32; i++)
            registros[i] = 0;

        registros[CS] = 0x00000000;

        registros[DS] = (1 << 16) | 0x0000;

        registros[IP] = registros[CS];

        printf("Procesador inicializado. CS: %08X | DS: %08X | IP %08X\n", registros[CS], registros[DS], registros[IP]);
    }
}

dword leer_valor_operando(byte tipo){
    dword valor = 0;

    switch(tipo){
        case 0x01:{
            valor = leer_memoria_byte(registros[IP]);
            registros[IP] += 1;
            break;
        }
        case 0x02:{
            byte b1 = leer_memoria_byte(registros[IP]);
            byte b2 = leer_memoria_byte(registros[IP]+1);
            valor  = (b1 << 8) | b2;
            registros[IP] += 2;
            break;
        }
        case 0x03:{
            byte b1 = leer_memoria_byte(registros[IP]);
            byte b2 = leer_memoria_byte(registros[IP]+1);
            byte b3 = leer_memoria_byte(registros[IP]+2);
            valor = (b1 << 16) | (b2 << 8) | b3;
            registros[IP] += 3;
            break;
        }


    }

    return valor;
}

void iniciar_ejecucion(const char *rutavmi){
    inicializar_tabla_funciones();

    printf("Iniciando ejecucion\n");

    word tamano_codigo = obtenerTamCodigo();
    dword limite_ejecucion = registros[CS] + tamano_codigo;

    while(registros[IP] != 0xFFFFFFFF &&
          registros[IP] >= registros[CS] &&
          registros[IP] < limite_ejecucion){

        if (pausa_interactiva && version == 2) {

            if (rutavmi != NULL) {
                printf("Breakpoint. Guardando estado...\n");

                byte *p_mem = obtener_puntero_memoria();
                dword *p_seg = obtener_tabla_segmentos();
                word tam_kib = TAMANO_MEMORIA / 1024;


                generar_imagen_vmi(rutavmi, registros, p_seg, p_mem, tam_kib);


                printf("\n[BREAKPOINT] IP: %04X | Presione 'g' (Go), 'q' (Quit) o 'Enter' (Step): ", registros[IP]);

                char tecla = getchar();
                if (tecla != '\n') {
                    // Limpiar el buffer si el usuario escribió una letra y apretó Enter
                    while(getchar() != '\n');
                }

                if (tecla == 'q' || tecla == 'Q') {
                    printf("Ejecucion abortada por el usuario.\n");
                    registros[IP] = 0xFFFFFFFF;
                    break;
                } else if (tecla == 'g' || tecla == 'G') {
                    pausa_interactiva = 0;
                } else if (tecla == '\n') {
                    pausa_interactiva = 1;
                }
            }else {
                pausa_interactiva = 0;
            }
        }

        byte primer_byte = leer_memoria_byte(registros[IP]);

        byte bits_altos = (primer_byte >> 6) & 0x03;
        byte bits_medios = (primer_byte >> 4) & 0x03;
        byte opc_bajo = primer_byte & 0x0F;

        byte opc, tipo_a, tipo_b;

        if(bits_medios != 0x00){
            // 2 operandos
            tipo_b = bits_altos;
            tipo_a = bits_medios;
            opc = 0x10 | opc_bajo;
        }
        else if(bits_altos != 0x00){
            // 1 operando
            tipo_a = bits_altos;
            tipo_b = 0x00;
            opc = opc_bajo;
        }else{
            // sin operandos
            tipo_a = 0x00;
            tipo_b = 0x00;
            opc = opc_bajo;
        }

        registros[OPC] = opc;

        registros[IP] += 1;



        dword valor_a = 0;
        dword valor_b = 0;

        if(tipo_b != 0x00){
            valor_b = leer_valor_operando(tipo_b);
        }

        if(tipo_a != 0x00){
            valor_a = leer_valor_operando(tipo_a);
        }



        registros[OP1] = (tipo_a << 24) | (valor_a & 0x00FFFFFF);
        registros[OP2] = (tipo_b << 24) | (valor_b & 0x00FFFFFF);


        tabla_funciones[registros[OPC]]();

    }
}


void inicializar_pila(dword argc, dword argv_ptr){
    if(version == 2 && registros[SS] != 0xFFFFFFFF){
        registros[SP] -= 4;
        escribir_memoria_dword(registros[SP], argv_ptr);

        registros[SP] -= 4;
        escribir_memoria_dword(registros[SP], argc);

        registros[SP] -= 4;
        escribir_memoria_dword(registros[SP], 0xFFFFFFFF);
    }
}

dword* obtener_puntero_registros(void) {
    return registros;
}
