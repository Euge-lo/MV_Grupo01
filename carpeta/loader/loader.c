#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include "loader.h"
#include "../cpu/cpu.h"
#include "../tipos.h"
#include "../memoria/memoria.h"

word entry_point;
dword argv_memoria;
int version;

bool cargarPrograma(const char *rutaArchivo, int cant_parametros, char *parametros[]){
    char firma[6] = {0};
    FILE *archivo = fopen(rutaArchivo, "rb");

    if (archivo == NULL) {
        printf("Error: No se pudo abrir el archivo %s \n", rutaArchivo);
        return false;
    }

    if (fread(firma, 1, 5, archivo) != 5) {
        printf("Error: Archivo demasiado corto.\n");
        fclose(archivo);
        return false;
    }

    if (strncmp(firma, "VMX26", 5) != 0) {
        printf("Error: Firma invalida.\n");
        fclose(archivo);
        return false;
    }

    if (fread(&version, 1, 1, archivo) != 1) {
        printf("Error: Archivo truncado al leer la version.\n");
        fclose(archivo);
        return false;
    }


    if (version == 1) {
        printf("Version validada correctamente, version 1 de la MV \n");
                  //Lectura del Tamano del Codigo
                  byte bufferTam[2];
                  if (fread(bufferTam, 1, 2, archivo) != 2) {
                     printf("Error: Archivo truncado. No se pudo leer el tamano del codigo.\n");
                     fclose(archivo);
                     return false;
                  }

                  word tamCodigo = (bufferTam[0] << 8) | bufferTam[1];
                  configurar_segmentos(tamCodigo);

                  printf("Tamano del bloque de codigo leido: %d bytes \n", tamCodigo);

                     // Volcado del Codigo en el Segmento 0 (Code Segment)
                     dword direccionCodigo = 0x00000000;

                     printf("Cargando %d bytes de codigo en la memoria...\n", tamCodigo);
                     for (int i = 0; i < tamCodigo; i++) {
                        byte byteLeido;
                        // Leemos 1 byte. Si fread no devuelve 1, el archivo esta corrupto o incompleto.
                        if (fread(&byteLeido, 1, 1, archivo) == 1) {
                              // Utilizamos la funcion de escritura de la memoria (asumimos que la creaste en memoria.c)
                              escribir_memoria_byte(direccionCodigo + i, byteLeido);
                        } else {
                              printf("Error: Archivo truncado durante la lectura de las instrucciones.\n");
                              fclose(archivo);
                              return false;
                        }
                     }

                     // Volcado de los Datos en el Segmento 1 (Data Segment)
                     dword direccionDatos = (1 << 16) | 0x0000;
                     dword desplazamiento = 0;
                     byte byteDato;

                     while (fread(&byteDato, 1, 1, archivo) == 1) {
                        escribir_memoria_byte(direccionDatos + desplazamiento, byteDato);
                        desplazamiento++;
                     }

                     printf("Se cargaron %d bytes de variables en el segmento de datos.\n", desplazamiento);

                     fclose(archivo);
                     printf("Carga finalizada con exito. La maquina virtual esta lista \n");
                     return true;

    }
    else
      if (version == 2) {
        printf("Version validada correctamente, version 2 de la MV\n");

        //Leer los 12 bytes de la cabecera
        byte bufferV2[12];
        if (fread(bufferV2, 1, 12, archivo) != 12) {
            printf("Error: Archivo truncado al leer la cabecera de la version 2.\n");
            fclose(archivo);
            return false;
        }

        //Extraer los datos
        word cs_size     = (bufferV2[0] << 8)  | bufferV2[1];
        word ds_size     = (bufferV2[2] << 8)  | bufferV2[3];
        word es_size     = (bufferV2[4] << 8)  | bufferV2[5];
        word ss_size     = (bufferV2[6] << 8)  | bufferV2[7];
        word ks_size     = (bufferV2[8] << 8)  | bufferV2[9];
        entry_point = (bufferV2[10] << 8) | bufferV2[11];

        // chwqueo de tamanos
        printf("Tamanos v2 -> CS: %d, DS: %d, ES: %d, SS: %d, KS: %d | Entry: %d\n", cs_size, ds_size, es_size, ss_size, ks_size, entry_point);

        word ps_size = 0;
        if (cant_parametros > 0 && parametros != NULL) {
            int totparams = cant_parametros + 1; //+1 por el archivo .vmx (argv[0])
            ps_size += strlen(rutaArchivo) + 1;
            for (int i = 0; i < cant_parametros; i++) {
                // strlen cuenta las letras, el +1 es para contar el '\0'
                ps_size += strlen(parametros[i]) + 1;
            }
            ps_size += (totparams * 4);
        }


        // Configurar tabla de segmentos
        configurar_segmentos_2(ps_size, ks_size, cs_size, ds_size, es_size, ss_size);

        dword direccionCS = registros[CS];
        dword direccionKS = registros[KS];

        // Volcado del Code Segment (CS)
        if (cs_size > 0) {
            printf("Cargando %d bytes en el Code Segment...\n", cs_size);
            for (int i = 0; i < cs_size; i++) {
                byte byteLeido;
                if (fread(&byteLeido, 1, 1, archivo) == 1) {
                    escribir_memoria_byte(direccionCS + i, byteLeido);
                } else {
                    printf("Error: Archivo truncado al leer el Code Segment.\n");
                    fclose(archivo);
                    return false;
                }
            }
        }

        // Volcado del Const Segment (KS)
        if (ks_size > 0) {
            printf("Cargando %d bytes en el Const Segment...\n", ks_size);
            for (int i = 0; i < ks_size; i++) {
                byte byteLeido;
                if (fread(&byteLeido, 1, 1, archivo) == 1) {
                    escribir_memoria_byte(direccionKS + i, byteLeido);
                } else {
                    printf("Error: Archivo truncado al leer el Const Segment.\n");
                    fclose(archivo);
                    return false;
                }
            }
        }

        // Volcado del Param Segment (PS)
        if (cant_parametros > 0 && parametros != NULL) {
            int total_params = cant_parametros + 1;
            dword direccionPS = registros[PS];
            dword offset_ps = 0;
            word offsets_inicio[total_params];

            printf("Volcando parametros en el Param Segment... \n");

            // 1. Primero volcamos el nombre del archivo .vmx (argv[0])
            offsets_inicio[0] = (word)offset_ps;
            for (int j = 0; rutaArchivo[j] != '\0'; j++) {
                escribir_memoria_byte(direccionPS + offset_ps, rutaArchivo[j]);
                offset_ps++;
            }
            escribir_memoria_byte(direccionPS + offset_ps, '\0');
            offset_ps++;

            // 2. Luego volcamos los parametros pasados despues de -p (argv[1..N])
            for (int i = 0; i < cant_parametros; i++) {
                offsets_inicio[i + 1] = (word)offset_ps;

                for (int j = 0; parametros[i][j] != '\0'; j++) {
                    escribir_memoria_byte(direccionPS + offset_ps, parametros[i][j]);
                    offset_ps++;
                }
                escribir_memoria_byte(direccionPS + offset_ps, '\0');
                offset_ps++;
            }

            // Guardamos la direccion logica donde empieza el arreglo argv
            argv_memoria = direccionPS + offset_ps;

            // 3. Volcamos los punteros de 4 bytes para todos (incluyendo argv[0])
            for (int i = 0; i < total_params; i++) {
                dword puntero_argv = (direccionPS & 0xFFFF0000) | offsets_inicio[i];
                escribir_memoria_dword(direccionPS + offset_ps, puntero_argv);
                offset_ps += 4;
            }

            printf("Se volcaron %d bytes en el Param Segment.\n", offset_ps);
        }
        else if (cant_parametros == 0) {
            argv_memoria = 0xFFFFFFFF;
        }


        printf("Carga de Version 2 finalizada con exito.\n");
        fclose(archivo);
        return true;
    }
      else {
        printf("Error: Version incompatible (%d).\n", version);
        fclose(archivo);
        return false;
    }
}

word get_entry_point(void){
    return entry_point;
}

bool generar_imagen_vmi(const char *rutaArchivo, dword registros[32], dword tabla_segmentos[8], byte *memoria, word tamano_memoria_kib) {
    FILE *archivo = fopen(rutaArchivo, "wb");
    if (archivo == NULL) {
        printf("Error: No se pudo crear el archivo de imagen %s\n", rutaArchivo);
        return false;
    }

    //Escritura del Header (8 bytes totales)
    // Bytes 0-4: Identificador
    fwrite("VMI26", 1, 5, archivo);

    // Byte 5: Version
    byte version = 1;
    fwrite(&version, 1, 1, archivo);

    // Bytes 6-7: memoria en KiB
    // Desplazamiento de bits para asegurar correcta lectura cruzada
    byte bufferTam[2];
    bufferTam[0] = (tamano_memoria_kib >> 8) & 0xFF;
    bufferTam[1] = tamano_memoria_kib & 0xFF;
    fwrite(bufferTam, 1, 2, archivo);

    byte buf4[4];

    // Escritura de Registros (32 x 4 = 128 bytes en Big-Endian)
    for (int i = 0; i < 32; i++) {
        buf4[0] = (registros[i] >> 24) & 0xFF;
        buf4[1] = (registros[i] >> 16) & 0xFF;
        buf4[2] = (registros[i] >> 8)  & 0xFF;
        buf4[3] =  registros[i]        & 0xFF;
        if (fwrite(buf4, 1, 4, archivo) != 4) {
            printf("Error al escribir los registros en el archivo VMI.\n");
            fclose(archivo);
            return false;
        }
    }

    // Tabla de descriptores de segmentos (8 x 4 = 32 bytes en Big-Endian)
    for (int i = 0; i < 8; i++) {
        buf4[0] = (tabla_segmentos[i] >> 24) & 0xFF;
        buf4[1] = (tabla_segmentos[i] >> 16) & 0xFF;
        buf4[2] = (tabla_segmentos[i] >> 8)  & 0xFF;
        buf4[3] =  tabla_segmentos[i]        & 0xFF;
        if (fwrite(buf4, 1, 4, archivo) != 4) {
            printf("Error al escribir la tabla de segmentos en el archivo VMI.\n");
            fclose(archivo);
            return false;
        }
    }

    // Memoria principal (variable)
    // Convertimos los KiB a bytes reales para saber cuanto volcar
    dword tamano_memoria_bytes = tamano_memoria_kib * 1024;
    if (fwrite(memoria, 1, tamano_memoria_bytes, archivo) != tamano_memoria_bytes) {
        printf("Error al escribir la memoria en el archivo VMI.\n");
        fclose(archivo);
        return false;
    }

    fclose(archivo);
    printf("Imagen generada correctamente: %s (Memoria volcada: %d KiB)\n", rutaArchivo, tamano_memoria_kib);
    return true;
}

// IMPORTANTE: SE NECESITA TENER LA RAM YA EXISTA (MALLOC PREVIO) PARA EJECUTAR cargar_imagen_vmi
bool cargar_imagen_vmi(const char *rutaArchivo, dword registros[32], dword tabla_segmentos[8], byte *memoria, word *tamano_memoria_kib) {
    FILE *archivo = fopen(rutaArchivo, "rb"); // "rb" para lectura binaria
    if (archivo == NULL) {
        printf("Error: No se pudo abrir el archivo de imagen %s\n", rutaArchivo);
        return false;
    }

    // Lectura y validacion del Header (8 bytes)
    char firma[6] = {0};
    if (fread(firma, 1, 5, archivo) != 5 || strncmp(firma, "VMI26", 5) != 0) {
        printf("Error: Firma invalida en el archivo VMI.\n");
        fclose(archivo);
        return false;
    }

    byte version_vmi;
    if (fread(&version_vmi, 1, 1, archivo) != 1 || version_vmi != 1) {
        printf("Error: Version de VMI incompatible.\n");
        fclose(archivo);
        return false;
    }
    version = 2; // La imagen .vmi siempre corresponde a MV2

    byte bufferTam[2];
    if (fread(bufferTam, 1, 2, archivo) != 2) {
        printf("Error: Archivo truncado al leer tamano de memoria.\n");
        fclose(archivo);
        return false;
    }

    // Reconstruimos el tamano en KiB
    *tamano_memoria_kib = (bufferTam[0] << 8) | bufferTam[1];
    dword tamano_memoria_bytes = (*tamano_memoria_kib) * 1024;

   byte buf4[4];

    // Lectura de Registros (128 bytes en Big-Endian)
    for (int i = 0; i < 32; i++) {
        if (fread(buf4, 1, 4, archivo) != 4) {
            printf("Error al leer los registros del archivo VMI.\n");
            fclose(archivo);
            return false;
        }
        registros[i] = ((dword)buf4[0] << 24) | ((dword)buf4[1] << 16) |
                       ((dword)buf4[2] << 8)  |  (dword)buf4[3];
    }

    // Tabla de descriptores de segmentos (32 bytes en Big-Endian)
    for (int i = 0; i < 8; i++) {
        if (fread(buf4, 1, 4, archivo) != 4) {
            printf("Error al leer la tabla de segmentos del VMI.\n");
            fclose(archivo);
            return false;
        }
        tabla_segmentos[i] = ((dword)buf4[0] << 24) | ((dword)buf4[1] << 16) |
                             ((dword)buf4[2] << 8)  |  (dword)buf4[3];
    }
    // Memoria principal
    if (fread(memoria, 1, tamano_memoria_bytes, archivo) != tamano_memoria_bytes) {
        printf("Error al leer la memoria del archivo VMI.\n");
        fclose(archivo);
        return false;
    }

    fclose(archivo);
    printf("Imagen cargada con exito: %s (Memoria restaurada: %d KiB)\n", rutaArchivo, *tamano_memoria_kib);
    return true;
}
