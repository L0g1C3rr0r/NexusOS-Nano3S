# SPDX-License-Identifier: MIT
# Offline, pristine git archive of bitcoin-core/secp256k1 v0.7.1
# (1a53f4961f337b4d166c25fce72ef0dc88806618), src include COPYING.
set(secp_archive "${CMAKE_CURRENT_LIST_DIR}/secp256k1-v0.7.1.tar.gz")
file(SHA256 "${secp_archive}" secp_sha)
if(NOT secp_sha STREQUAL "c122b94208828bdcbe5212e9ddb81c5633405ef4bc641748344f74e3398a131f")
    message(FATAL_ERROR "Unexpected secp256k1 archive")
endif()
set(secp_dir "${CMAKE_CURRENT_BINARY_DIR}/secp256k1")
execute_process(COMMAND "${CMAKE_COMMAND}" -E tar xzf "${secp_archive}"
                WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}" RESULT_VARIABLE archive_error)
if(archive_error)
    message(FATAL_ERROR "Cannot extract secp256k1")
endif()
add_library(nexus_secp STATIC "${secp_dir}/src/secp256k1.c"
    "${secp_dir}/src/precomputed_ecmult.c" "${secp_dir}/src/precomputed_ecmult_gen.c")
# Use upstream's small precomputed tables for an embedded flash budget.
target_compile_definitions(nexus_secp PRIVATE ECMULT_WINDOW_SIZE=8 COMB_BLOCKS=2 COMB_TEETH=5
    ENABLE_MODULE_ELLSWIFT=1
    ENABLE_MODULE_SCHNORRSIG=1 ENABLE_MODULE_EXTRAKEYS=1)
target_include_directories(nexus_secp PUBLIC "${secp_dir}/include")

function(nexus_sv2 target)
    target_compile_definitions(${target} PUBLIC NEXUS_SV2=1)
    target_sources(${target} PRIVATE "${M}/miner_core/stratum/sv2_noise.c"
        "${M}/miner_core/stratum/sv2.c")
    target_link_libraries(${target} PUBLIC nexus_secp OpenSSL::Crypto m pthread)
endfunction()
