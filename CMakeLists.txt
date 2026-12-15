cmake_minimum_required(VERSION 3.24)
project(pq_signature_native VERSION 0.1.0 LANGUAGES C)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

if(CMAKE_CROSSCOMPILING OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "Use a native 64-bit build host")
endif()
execute_process(COMMAND "${CMAKE_C_COMPILER}" -dumpmachine OUTPUT_VARIABLE triple
    OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
if(triple MATCHES "^x86_64-")
    set(arch x64)
    set(cpu AMD64)
    set(rust_arch x86_64)
elseif(triple MATCHES "^(arm64|aarch64)-")
    set(arch arm64)
    set(cpu ARM64)
    set(rust_arch aarch64)
else()
    message(FATAL_ERROR "Unsupported target: ${triple}")
endif()
if(WIN32)
    set(os win)
    if(NOT MINGW)
        message(FATAL_ERROR "Select MinGW-w64 GCC or LLVM-MinGW for SQIsign")
    endif()
elseif(APPLE)
    set(os osx)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(os linux)
else()
    message(FATAL_ERROR "Unsupported system: ${CMAKE_SYSTEM_NAME}")
endif()
set(native_dir runtimes/${os}-${arch}/native)

function(fetch_source repo revision hash destination)
    set(archive "${CMAKE_CURRENT_BINARY_DIR}/${revision}.zip")
    file(DOWNLOAD "https://codeload.github.com/${repo}/zip/${revision}" "${archive}"
        EXPECTED_HASH SHA256=${hash} TLS_VERIFY ON TIMEOUT 120)
    file(ARCHIVE_EXTRACT INPUT "${archive}" DESTINATION "${CMAKE_CURRENT_BINARY_DIR}/sources")
    get_filename_component(name "${repo}" NAME)
    set(${destination} "${CMAKE_CURRENT_BINARY_DIR}/sources/${name}-${revision}" PARENT_SCOPE)
endfunction()

fetch_source(r3e-network/uov-is-pkc 3e88bb71457f446fac66a65e1e5c78a89c51b4d0
    ff2990e483ceb1c02628f8856e6cfd43c9a4fd8df29b9673bbf42a0af13ef098 uov)
fetch_source(SQISign/the-sqisign 6d017708db403bf83977fa70770fc4f7f9e9ff21
    95308dd39f618e19ff8c9334989426f958a56e3dd64b829906e35c089865d07f sqi)

# Avoid an implicit dependency on libunwind.dll from Windows gnullvm Rust.
if(WIN32)
    execute_process(COMMAND rustup which --toolchain stable-${rust_arch}-pc-windows-msvc rustc
        OUTPUT_VARIABLE rustc OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
    get_filename_component(rust_bin "${rustc}" DIRECTORY)
    set(cargo "${CMAKE_COMMAND}" -E env "RUSTC=${rustc}" "${rust_bin}/cargo.exe")
    set(uov_name uov_is_pkc.dll)
else()
    find_program(cargo cargo REQUIRED)
    set(uov_name libuov_is_pkc${CMAKE_SHARED_LIBRARY_SUFFIX})
endif()
set(target_dir "${CMAKE_CURRENT_BINARY_DIR}/cargo")
set(uov_library "${target_dir}/release/${uov_name}")
add_custom_target(uov_is_pkc ALL
    COMMAND ${cargo} build --lib --release --locked --target-dir "${target_dir}"
    WORKING_DIRECTORY "${uov}" BYPRODUCTS "${uov_library}" VERBATIM)

# Only the p324_3 reference verifier and its arithmetic dependencies.
add_library(neo_sqisign_i SHARED validate.c
    ${sqi}/src/sqisign.c
    ${sqi}/src/common/generic/fips202.c
    ${sqi}/src/common/generic/mem.c
    ${sqi}/src/common/generic/prng.c
    ${sqi}/src/common/generic/randombytes_system.c
    ${sqi}/src/gf/ref/p324_3/fp_p324_3.c
    ${sqi}/src/precomp/ref/p324_3/e0_basis.c
    ${sqi}/src/precomp/ref/p324_3/ec_params.c)
target_include_directories(neo_sqisign_i PRIVATE
    ${sqi}/include ${sqi}/src/common/generic/include ${sqi}/src/precomp/ref/p324_3/include)
foreach(module gf ec hd mp verification)
    target_include_directories(neo_sqisign_i PRIVATE ${sqi}/src/${module}/ref/include)
    file(GLOB sources "${sqi}/src/${module}/ref/lvlx/*.c")
    target_sources(neo_sqisign_i PRIVATE ${sources})
endforeach()
target_compile_definitions(neo_sqisign_i PRIVATE NDEBUG SQISIGN_BUILD_TYPE_REF SQISIGN_GF_IMPL_REF
    SQISIGN_VARIANT=p324_3 RADIX_64 HAVE_UINT128 RANDOMBYTES_SYSTEM TARGET_${cpu})
target_compile_options(neo_sqisign_i PRIVATE -O2 -fno-strict-aliasing -fvisibility=hidden)
if(WIN32)
    set_target_properties(neo_sqisign_i PROPERTIES PREFIX "")
    target_link_options(neo_sqisign_i PRIVATE -static -Wl,--no-insert-timestamp)
    target_link_libraries(neo_sqisign_i PRIVATE advapi32)
else()
    target_link_libraries(neo_sqisign_i PRIVATE m)
endif()

enable_testing()
add_executable(verify tests/verify.c)
target_link_libraries(verify PRIVATE ${CMAKE_DL_LIBS})
add_test(NAME public_vectors COMMAND verify "${uov_library}" "$<TARGET_FILE:neo_sqisign_i>"
    "${CMAKE_CURRENT_SOURCE_DIR}/tests")

file(READ "${sqi}/NOTICE" notice)
file(READ "${sqi}/src/common/generic/randombytes_system.c" entropy)
string(FIND "${entropy}" "#include" end)
string(SUBSTRING "${entropy}" 0 ${end} entropy_license)
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/SQIsign.NOTICE" "${notice}\n${entropy_license}")
install(FILES "${uov_library}" "$<TARGET_FILE:neo_sqisign_i>" "${CMAKE_CURRENT_BINARY_DIR}/SQIsign.NOTICE"
    DESTINATION "${native_dir}")
install(FILES "${uov}/LICENSE" DESTINATION "${native_dir}" RENAME UOV.LICENSE)
install(FILES "${sqi}/LICENSE" DESTINATION "${native_dir}" RENAME SQIsign.LICENSE)
