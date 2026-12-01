#include <iostream>
#include <cassert>
#include "hardware/common/types.h"

int sc_main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;
    std::cout << "[Unit Test] Verificando especificaciones de tipos base ByteCompress-8..." << std::endl;

    // 1. Verificacion del ancho de datos (8 bits)
    bc8::dato_t d = 0xFF;
    assert(d == 255);
    d += 1;
    // En sc_uint<8>, 0xFF + 1 debe desbordar a 0x00
    assert(d == 0x00);
    std::cout << "  [PASS] Ancho de datos de 8 bits y desbordamiento correcto." << std::endl;

    // 2. Verificacion del ancho de direccion (10 bits)
    bc8::direccion_t a = 0x3FF; // 1023
    assert(a == 1023);
    a += 1;
    // En sc_uint<10>, 0x3FF + 1 debe desbordar a 0x000
    assert(a == 0x000);
    std::cout << "  [PASS] Direccionamiento de 10 bits (0 - 1023) y desbordamiento correcto." << std::endl;

    // 3. Verificacion de constantes de memoria Harvard (1 KiB c/u)
    assert(bc8::TAMANO_MEM_INSTRUCCIONES_BYTES == 1024);
    assert(bc8::TAMANO_MEM_DATOS_BYTES == 1024);
    assert(bc8::MASCARA_DIRECCION == 0x03FF);
    std::cout << "  [PASS] Constantes de capacidad Harvard (1 KiB Instr / 1 KiB Datos)." << std::endl;

    // 4. Verificacion de identificadores de registros (R0-R3)
    assert(bc8::REG_R0 == 0);
    assert(bc8::REG_R1 == 1);
    assert(bc8::REG_R2 == 2);
    assert(bc8::REG_R3 == 3);
    std::cout << "  [PASS] Indices de registros R0-R3 conformes." << std::endl;

    std::cout << "[Unit Test] Todas las pruebas unitarias de infraestructura pasaron con exito." << std::endl;
    return 0;
}
