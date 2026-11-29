cmake_minimum_required(VERSION 3.20)

project(
    Talhion
    VERSION 0.7.1
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

FetchContent_Declare(
    cpp_httplib
    GIT_REPOSITORY https://github.com/yhirose/cpp-httplib.git
    GIT_TAG v0.18.1
)
FetchContent_MakeAvailable(cpp_httplib)

FetchContent_Declare(
    nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG v3.12.0
)
FetchContent_MakeAvailable(nlohmann_json)

find_package(SQLite3 REQUIRED)
find_package(Threads REQUIRED)

add_library(
    talhion_backend
    STATIC

    clima.cpp
    database_migrations.cpp

    talhoes_service.cpp
    pragas_service.cpp
    clima_service.cpp
    risco_service.cpp
    alertas_service.cpp
    historico_service.cpp
    relatorios_service.cpp

    auth_service.cpp
    producoes_service.cpp
    configuracoes_service.cpp
    notificacoes_service.cpp
    dashboard_service.cpp
    meteorologia_service.cpp
)

target_link_libraries(
    talhion_backend
    PUBLIC
    SQLite3::SQLite3
    nlohmann_json::nlohmann_json
)

target_include_directories(
    talhion_backend
    PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

if(WIN32)
    target_link_libraries(talhion_backend PUBLIC bcrypt winhttp)
endif()

add_executable(
    talhion_api
    api_main.cpp
    api_server.cpp
)

target_compile_definitions(
    talhion_api
    PRIVATE
    TALHION_PROJECT_DIR="${CMAKE_SOURCE_DIR}"
)

target_link_libraries(
    talhion_api
    PRIVATE
    talhion_backend
    Threads::Threads
    httplib::httplib
    nlohmann_json::nlohmann_json
)

find_path(RAYLIB_INCLUDE_DIR raylib.h)
find_library(RAYLIB_LIBRARY raylib)

if(RAYLIB_INCLUDE_DIR AND RAYLIB_LIBRARY)
    add_executable(
        talhion
        main.cpp
        banco.cpp
        menu.cpp
        talhoes.cpp
        pragas.cpp
        risco.cpp
        alertas.cpp
        historico.cpp
        relatorios.cpp
        visualizacao.cpp
    )

    target_compile_definitions(
        talhion
        PRIVATE
        TALHION_PROJECT_DIR="${CMAKE_SOURCE_DIR}"
    )

    target_include_directories(talhion PRIVATE ${RAYLIB_INCLUDE_DIR})
    target_link_libraries(talhion PRIVATE talhion_backend ${RAYLIB_LIBRARY})

    if(WIN32)
        target_link_libraries(talhion PRIVATE opengl32 gdi32 winmm)
    endif()
else()
    message(WARNING "Raylib nao encontrada. O terminal nao sera compilado, mas a API continuara disponivel.")
endif()
