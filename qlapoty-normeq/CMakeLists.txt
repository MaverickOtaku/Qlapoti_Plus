cmake_minimum_required(VERSION 3.16)
project(qlapoty_normeq_comparison C)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_EXTENSIONS ON)
set(CMAKE_C_STANDARD_REQUIRED ON)

find_path(GMP_INCLUDE gmp.h REQUIRED)
find_library(GMP_LIB gmp REQUIRED)
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
  add_compile_definitions(RADIX_64)
else()
  add_compile_definitions(RADIX_32)
endif()
add_compile_definitions(RANDOMBYTES_C)

set(QDIR ${CMAKE_CURRENT_SOURCE_DIR}/src/quaternion/ref/generic)
set(COMMON_SOURCES
  ${QDIR}/intbig.c
  ${QDIR}/algebra.c
  ${QDIR}/ideal.c
  ${QDIR}/dim4.c
  ${QDIR}/dim2.c
  ${QDIR}/integers.c
  ${QDIR}/lattice.c
  ${QDIR}/lat_ball.c
  ${QDIR}/finit.c
  ${QDIR}/printer.c
  ${QDIR}/lll/l2.c
  ${QDIR}/lll/lll_verification.c
  ${QDIR}/lll/lll_applications.c
  ${QDIR}/rationals.c
  ${QDIR}/normeq.c
  ${QDIR}/hnf/hnf_internal.c
  ${QDIR}/hnf/hnf.c
  ${QDIR}/test/random_input_generation.c
  src/common/ref/randombytes_ctrdrbg.c
  src/common/ref/aes_c.c
)

# Only the qlapoti.c selection differs.  Dependencies, compiler flags,
# test data generator and solver verification stay the same.
foreach(LEVEL 1 3 5)
  set(PREC ${CMAKE_CURRENT_SOURCE_DIR}/src/precomp/ref/lvl${LEVEL})
  foreach(VARIANT original optimized)
    add_executable(normeq_${VARIANT}_lvl${LEVEL}
      benchmark/normeq_bench.c
      variants/${VARIANT}/qlapoti.c
      ${COMMON_SOURCES}
      ${PREC}/quaternion_data.c
    )
    target_include_directories(normeq_${VARIANT}_lvl${LEVEL} PRIVATE
      ${GMP_INCLUDE}
      include
      src/common/ref/include
      src/common/generic/include
      ${QDIR}/include
      ${QDIR}/internal_quaternion_headers
      ${PREC}/include
    )
    target_compile_options(normeq_${VARIANT}_lvl${LEVEL} PRIVATE -O3)
    target_link_libraries(normeq_${VARIANT}_lvl${LEVEL} PRIVATE ${GMP_LIB} m)
  endforeach()
endforeach()
