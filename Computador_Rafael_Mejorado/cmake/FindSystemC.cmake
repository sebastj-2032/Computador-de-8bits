# FindSystemC.cmake
# Modulo de busqueda robusto para la biblioteca Accellera SystemC

find_path(SystemC_INCLUDE_DIR NAMES systemc.h
    PATHS
        "$ENV{SYSTEMC_HOME}/include"
        "C:/msys64/mingw64/include"
        "/usr/local/systemc/include"
        "/usr/include"
)

find_library(SystemC_LIBRARY NAMES systemc libsystemc
    PATHS
        "$ENV{SYSTEMC_HOME}/lib"
        "$ENV{SYSTEMC_HOME}/lib-linux64"
        "C:/msys64/mingw64/lib"
        "/usr/local/systemc/lib"
        "/usr/lib"
        "/usr/lib/x86_64-linux-gnu"
)

include(FindPackageHandleStandardArgs)
find_package_handle_standard_args(SystemC DEFAULT_MSG SystemC_INCLUDE_DIR SystemC_LIBRARY)

if (SystemC_FOUND)
    set(SystemC_INCLUDE_DIRS ${SystemC_INCLUDE_DIR})
    set(SystemC_LIBRARIES ${SystemC_LIBRARY})

    if (NOT TARGET SystemC::systemc)
        add_library(SystemC::systemc UNKNOWN IMPORTED)
        set_target_properties(SystemC::systemc PROPERTIES
            IMPORTED_LOCATION "${SystemC_LIBRARY}"
            INTERFACE_INCLUDE_DIRECTORIES "${SystemC_INCLUDE_DIR}"
        )

        # En plataformas basadas en MinGW / Unix, enlazar soporte de hilos
        find_package(Threads REQUIRED)
        set_property(TARGET SystemC::systemc APPEND PROPERTY
            INTERFACE_LINK_LIBRARIES Threads::Threads
        )

        # En MinGW con MSYS2, libsystemc.a incluye simbolos estaticos e import stubs
        # requiriendo permitir definiciones multiples al enlazar
        if (MINGW)
            set_property(TARGET SystemC::systemc APPEND PROPERTY
                INTERFACE_LINK_OPTIONS "-Wl,--allow-multiple-definition"
            )
        endif()
    endif()
endif()
