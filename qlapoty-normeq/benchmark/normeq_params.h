#ifndef QLAPOTY_NORMEQ_PARAMETERS_H
#define QLAPOTY_NORMEQ_PARAMETERS_H
#include <quaternion.h>
#include <quaternion_data.h>
#include <quaternion_constants.h>
// Parameters retained from the upstream arithmetic benchmark.
static const quat_represent_integer_params_t QUAT_represent_integer_params = {
    .algebra = &QUATALG_PINFTY,
    .order = &(EXTREMAL_ORDERS[0]),
    .primality_test_iterations = QUAT_primality_num_iter,
};
static const ibz_cornacchia_extended_params_t QUAT_cornacchia_extended_params = {
    .bad_primes_prod = &ibz_const_one,
    .primality_test_iterations = QUAT_primality_num_iter,
    .prime_list = &(QUAT_small_primes_where_neg_q_square[0]),
    .prime_list_length = QUAT_good_prime_lists_length,
    .q = 1,
};
#endif
