#include <sig.h>
#include <string.h>
#include <encoded_sizes.h>
#include <verification.h>
#include <sqisign_hotspots.h>
#if defined(ENABLE_SIGN)
#include <signature.h>
#endif

#ifdef SQISIGN_BENCH_HOTSPOTS
#include <inttypes.h>
#include <stdio.h>

typedef struct {
    const char *name;
    int parent;
    int depth;
} hotspot_def_t;

static uint64_t hotspot_cycles[SQISIGN_HS_COUNT];
static uint64_t hotspot_calls[SQISIGN_HS_COUNT];
static uint64_t stat_sum[SQISIGN_STAT_COUNT];
static uint64_t stat_count[SQISIGN_STAT_COUNT];
static uint64_t stat_max[SQISIGN_STAT_COUNT];

#define HS_PARENT_NONE (-1)

static const hotspot_def_t hotspot_defs[SQISIGN_HS_COUNT] = {
    [SQISIGN_HS_API_KEYPAIR] = { "api.keypair", HS_PARENT_NONE, 0 },
    [SQISIGN_HS_API_KEYPAIR_INIT] = { "api.keypair.init", SQISIGN_HS_API_KEYPAIR, 1 },
    [SQISIGN_HS_API_KEYPAIR_PROTOCOL] = { "api.keypair.protocols_keygen", SQISIGN_HS_API_KEYPAIR, 1 },
    [SQISIGN_HS_API_KEYPAIR_SERIALIZE] = { "api.keypair.serialize", SQISIGN_HS_API_KEYPAIR, 1 },
    [SQISIGN_HS_API_KEYPAIR_FINALIZE] = { "api.keypair.finalize", SQISIGN_HS_API_KEYPAIR, 1 },

    [SQISIGN_HS_KEYGEN_RANDOM_IDEAL] = { "keygen.random_ideal", SQISIGN_HS_API_KEYPAIR_PROTOCOL, 2 },
    [SQISIGN_HS_KEYGEN_REDUCE_EQUIV] = { "keygen.reduce_equiv", SQISIGN_HS_API_KEYPAIR_PROTOCOL, 2 },
    [SQISIGN_HS_KEYGEN_IDEAL_TO_ISOGENY] = { "keygen.ideal_to_isogeny", SQISIGN_HS_API_KEYPAIR_PROTOCOL, 2 },
    [SQISIGN_HS_KEYGEN_PK_BASIS_HINT] = { "keygen.pk_basis_hint", SQISIGN_HS_API_KEYPAIR_PROTOCOL, 2 },
    [SQISIGN_HS_KEYGEN_BASIS_CHANGE_TATE] = { "keygen.basis_change_tate", SQISIGN_HS_API_KEYPAIR_PROTOCOL, 2 },

    [SQISIGN_HS_API_SIGN] = { "api.sign", HS_PARENT_NONE, 0 },
    [SQISIGN_HS_API_SIGN_INIT_DECODE] = { "api.sign.init_decode_sk", SQISIGN_HS_API_SIGN, 1 },
    [SQISIGN_HS_API_SIGN_MESSAGE_COPY] = { "api.sign.message_copy", SQISIGN_HS_API_SIGN, 1 },
    [SQISIGN_HS_API_SIGN_PROTOCOL] = { "api.sign.protocols_sign", SQISIGN_HS_API_SIGN, 1 },
    [SQISIGN_HS_API_SIGN_SERIALIZE] = { "api.sign.serialize", SQISIGN_HS_API_SIGN, 1 },
    [SQISIGN_HS_API_SIGN_FINALIZE] = { "api.sign.finalize", SQISIGN_HS_API_SIGN, 1 },

    [SQISIGN_HS_SIGN_COMMIT] = { "sign.commit", SQISIGN_HS_API_SIGN_PROTOCOL, 2 },
    [SQISIGN_HS_SIGN_COMMIT_RANDOM_IDEAL] = { "commit.random_ideal", SQISIGN_HS_SIGN_COMMIT, 3 },
    [SQISIGN_HS_SIGN_COMMIT_REDUCE_EQUIV] = { "commit.reduce_equiv", SQISIGN_HS_SIGN_COMMIT, 3 },
    [SQISIGN_HS_SIGN_COMMIT_IDEAL_TO_ISOGENY] = { "commit.ideal_to_isogeny", SQISIGN_HS_SIGN_COMMIT, 3 },
    [SQISIGN_HS_SIGN_HASH_CHALLENGE] = { "sign.hash_to_challenge", SQISIGN_HS_API_SIGN_PROTOCOL, 2 },
    [SQISIGN_HS_SIGN_CHALLENGE_IDEAL] = { "sign.challenge_ideal", SQISIGN_HS_API_SIGN_PROTOCOL, 2 },
    [SQISIGN_HS_SIGN_RESPONSE_QUAT] = { "sign.response_quat", SQISIGN_HS_API_SIGN_PROTOCOL, 2 },
    [SQISIGN_HS_SIGN_RESPONSE_SECRET_INTER] = { "response.secret_inter", SQISIGN_HS_SIGN_RESPONSE_QUAT, 3 },
    [SQISIGN_HS_SIGN_RESPONSE_CONJ_COMMIT] = { "response.conj_commit", SQISIGN_HS_SIGN_RESPONSE_QUAT, 3 },
    [SQISIGN_HS_SIGN_RESPONSE_LATTICE_INTERSECT] = { "response.lattice_intersect", SQISIGN_HS_SIGN_RESPONSE_QUAT, 3 },
    [SQISIGN_HS_SIGN_RESPONSE_SAMPLE] = { "response.sample", SQISIGN_HS_SIGN_RESPONSE_QUAT, 3 },
    [SQISIGN_HS_SIGN_BACKTRACKING] = { "sign.backtracking", SQISIGN_HS_API_SIGN_PROTOCOL, 2 },
    [SQISIGN_HS_SIGN_AUX_NORM_HELPERS] = { "sign.aux_norm_helpers", SQISIGN_HS_API_SIGN_PROTOCOL, 2 },
    [SQISIGN_HS_SIGN_AUX_NORM] = { "aux.norm", SQISIGN_HS_SIGN_AUX_NORM_HELPERS, 3 },
    [SQISIGN_HS_SIGN_AUX_CREATE_IDEAL] = { "aux.create_ideal", SQISIGN_HS_SIGN_AUX_NORM_HELPERS, 3 },
    [SQISIGN_HS_SIGN_AUX_INVMOD] = { "aux.invmod", SQISIGN_HS_SIGN_AUX_NORM_HELPERS, 3 },
    [SQISIGN_HS_SIGN_EVAL_AUX_ISOGENY] = { "sign.eval_aux_isogeny", SQISIGN_HS_API_SIGN_PROTOCOL, 2 },
    [SQISIGN_HS_SIGN_EVAL_AUX_SAMPLE_IDEAL] = { "eval_aux.sample_ideal", SQISIGN_HS_SIGN_EVAL_AUX_ISOGENY, 3 },
    [SQISIGN_HS_SIGN_EVAL_AUX_INTER] = { "eval_aux.inter", SQISIGN_HS_SIGN_EVAL_AUX_ISOGENY, 3 },
    [SQISIGN_HS_SIGN_EVAL_AUX_IDEAL_TO_ISOGENY] = { "eval_aux.ideal_to_isogeny", SQISIGN_HS_SIGN_EVAL_AUX_ISOGENY, 3 },
    [SQISIGN_HS_SIGN_DBL_REDUCE_BASES] = { "sign.dbl_reduce_bases", SQISIGN_HS_API_SIGN_PROTOCOL, 2 },
    [SQISIGN_HS_SIGN_DIM2_CHALLENGE] = { "sign.dim2_challenge", SQISIGN_HS_API_SIGN_PROTOCOL, 2 },
    [SQISIGN_HS_SIGN_DIM2_EC_MUL] = { "dim2.ec_mul", SQISIGN_HS_SIGN_DIM2_CHALLENGE, 3 },
    [SQISIGN_HS_SIGN_DIM2_DOUBLE] = { "dim2.double", SQISIGN_HS_SIGN_DIM2_CHALLENGE, 3 },
    [SQISIGN_HS_SIGN_DIM2_THETA_CHAIN] = { "dim2.theta_chain", SQISIGN_HS_SIGN_DIM2_CHALLENGE, 3 },
    [SQISIGN_HS_SIGN_SMALL_CHAIN] = { "sign.small_chain", SQISIGN_HS_API_SIGN_PROTOCOL, 2 },
    [SQISIGN_HS_SIGN_CHALLENGE_CODOMAIN] = { "sign.challenge_codomain", SQISIGN_HS_API_SIGN_PROTOCOL, 2 },
    [SQISIGN_HS_SIGN_CODOMAIN_LADDER] = { "codomain.ladder", SQISIGN_HS_SIGN_CHALLENGE_CODOMAIN, 3 },
    [SQISIGN_HS_SIGN_CODOMAIN_DBL] = { "codomain.dbl", SQISIGN_HS_SIGN_CHALLENGE_CODOMAIN, 3 },
    [SQISIGN_HS_SIGN_CODOMAIN_EVAL_EVEN] = { "codomain.eval_even", SQISIGN_HS_SIGN_CHALLENGE_CODOMAIN, 3 },
    [SQISIGN_HS_SIGN_CODOMAIN_ISOM] = { "codomain.isom", SQISIGN_HS_SIGN_CHALLENGE_CODOMAIN, 3 },
    [SQISIGN_HS_SIGN_SET_AUX_CURVE] = { "sign.set_aux_curve", SQISIGN_HS_API_SIGN_PROTOCOL, 2 },
    [SQISIGN_HS_SIGN_BASIS_CHANGE] = { "sign.basis_change", SQISIGN_HS_API_SIGN_PROTOCOL, 2 },
    [SQISIGN_HS_SIGN_BASIS_HINTS] = { "basis.hints", SQISIGN_HS_SIGN_BASIS_CHANGE, 3 },
    [SQISIGN_HS_SIGN_BASIS_TATE_INVERT] = { "basis.tate_invert", SQISIGN_HS_SIGN_BASIS_CHANGE, 3 },
    [SQISIGN_HS_SIGN_BASIS_MATRIX_APPLY] = { "basis.matrix_apply", SQISIGN_HS_SIGN_BASIS_CHANGE, 3 },
    [SQISIGN_HS_SIGN_BASIS_TATE_CHALLENGE] = { "basis.tate_challenge", SQISIGN_HS_SIGN_BASIS_CHANGE, 3 },

    [SQISIGN_HS_API_OPEN] = { "api.open", HS_PARENT_NONE, 0 },
    [SQISIGN_HS_API_OPEN_DECODE] = { "api.open.decode", SQISIGN_HS_API_OPEN, 1 },
    [SQISIGN_HS_API_OPEN_PROTOCOL] = { "api.open.protocols_verify", SQISIGN_HS_API_OPEN, 1 },
    [SQISIGN_HS_API_OPEN_MESSAGE_COPY] = { "api.open.message_copy", SQISIGN_HS_API_OPEN, 1 },

    [SQISIGN_HS_VERIFY_CHECK_MATRIX] = { "verify.check_matrix", SQISIGN_HS_API_OPEN_PROTOCOL, 2 },
    [SQISIGN_HS_VERIFY_CURVE_SETUP] = { "verify.curve_setup", SQISIGN_HS_API_OPEN_PROTOCOL, 2 },
    [SQISIGN_HS_VERIFY_COMPUTE_CHALLENGE] = { "verify.compute_challenge", SQISIGN_HS_API_OPEN_PROTOCOL, 2 },
    [SQISIGN_HS_VERIFY_CHALLENGE_BASIS_HINT] = { "challenge.basis_hint", SQISIGN_HS_VERIFY_COMPUTE_CHALLENGE, 3 },
    [SQISIGN_HS_VERIFY_CHALLENGE_LADDER] = { "challenge.ladder", SQISIGN_HS_VERIFY_COMPUTE_CHALLENGE, 3 },
    [SQISIGN_HS_VERIFY_CHALLENGE_DBL] = { "challenge.dbl", SQISIGN_HS_VERIFY_COMPUTE_CHALLENGE, 3 },
    [SQISIGN_HS_VERIFY_CHALLENGE_EVAL_EVEN] = { "challenge.eval_even", SQISIGN_HS_VERIFY_COMPUTE_CHALLENGE, 3 },
    [SQISIGN_HS_VERIFY_BASIS] = { "verify.basis", SQISIGN_HS_API_OPEN_PROTOCOL, 2 },
    [SQISIGN_HS_VERIFY_BASIS_CHALL_HINT] = { "basis.challenge_hint", SQISIGN_HS_VERIFY_BASIS, 3 },
    [SQISIGN_HS_VERIFY_BASIS_CHALL_DBL] = { "basis.challenge_dbl", SQISIGN_HS_VERIFY_BASIS, 3 },
    [SQISIGN_HS_VERIFY_BASIS_AUX_HINT] = { "basis.aux_hint", SQISIGN_HS_VERIFY_BASIS, 3 },
    [SQISIGN_HS_VERIFY_BASIS_AUX_DBL] = { "basis.aux_dbl", SQISIGN_HS_VERIFY_BASIS, 3 },
    [SQISIGN_HS_VERIFY_BASIS_MATRIX_APPLY] = { "basis.matrix_apply", SQISIGN_HS_VERIFY_BASIS, 3 },
    [SQISIGN_HS_VERIFY_MATRIX_APPLY_P] = { "matrix_apply.P", SQISIGN_HS_VERIFY_BASIS_MATRIX_APPLY, 4 },
    [SQISIGN_HS_VERIFY_MATRIX_APPLY_Q] = { "matrix_apply.Q", SQISIGN_HS_VERIFY_BASIS_MATRIX_APPLY, 4 },
    [SQISIGN_HS_VERIFY_MATRIX_APPLY_PMQ] = { "matrix_apply.PmQ", SQISIGN_HS_VERIFY_BASIS_MATRIX_APPLY, 4 },
    [SQISIGN_HS_VERIFY_TWO_RESPONSE] = { "verify.two_response", SQISIGN_HS_API_OPEN_PROTOCOL, 2 },
    [SQISIGN_HS_VERIFY_COMMITMENT] = { "verify.commitment", SQISIGN_HS_API_OPEN_PROTOCOL, 2 },
    [SQISIGN_HS_VERIFY_COMMITMENT_SPECIAL] = { "commitment.special_case", SQISIGN_HS_VERIFY_COMMITMENT, 3 },
    [SQISIGN_HS_VERIFY_COMMITMENT_THETA] = { "commitment.theta_chain", SQISIGN_HS_VERIFY_COMMITMENT, 3 },
    [SQISIGN_HS_VERIFY_HASH] = { "verify.hash_to_challenge", SQISIGN_HS_API_OPEN_PROTOCOL, 2 },
    [SQISIGN_HS_VERIFY_COMPARE] = { "verify.compare", SQISIGN_HS_API_OPEN_PROTOCOL, 2 },

    [SQISIGN_HS_EC_EVAL_EVEN_COPY_CURVE] = { "ec_eval_even.copy_curve", SQISIGN_HS_VERIFY_CHALLENGE_EVAL_EVEN, 4 },
    [SQISIGN_HS_EC_EVAL_EVEN_NORMALIZE] = { "ec_eval_even.normalize_A24", SQISIGN_HS_VERIFY_CHALLENGE_EVAL_EVEN, 4 },
    [SQISIGN_HS_EC_EVAL_EVEN_SETUP] = { "ec_eval_even.setup", SQISIGN_HS_VERIFY_CHALLENGE_EVAL_EVEN, 4 },
    [SQISIGN_HS_EC_EVAL_EVEN_SPLIT_DOUBLINGS] = { "ec_eval_even.split_doublings", SQISIGN_HS_VERIFY_CHALLENGE_EVAL_EVEN, 4 },
    [SQISIGN_HS_EC_EVAL_EVEN_FIRST_CHECK] = { "ec_eval_even.first_check", SQISIGN_HS_VERIFY_CHALLENGE_EVAL_EVEN, 4 },
    [SQISIGN_HS_EC_EVAL_EVEN_XISOG4] = { "ec_eval_even.xisog4", SQISIGN_HS_VERIFY_CHALLENGE_EVAL_EVEN, 4 },
    [SQISIGN_HS_EC_EVAL_EVEN_XEVAL4_SPLITS] = { "ec_eval_even.xeval4_splits", SQISIGN_HS_VERIFY_CHALLENGE_EVAL_EVEN, 4 },
    [SQISIGN_HS_EC_EVAL_EVEN_XEVAL4_POINTS] = { "ec_eval_even.xeval4_points", SQISIGN_HS_VERIFY_CHALLENGE_EVAL_EVEN, 4 },
    [SQISIGN_HS_EC_EVAL_EVEN_FINAL2_CHECK] = { "ec_eval_even.final2_check", SQISIGN_HS_VERIFY_CHALLENGE_EVAL_EVEN, 4 },
    [SQISIGN_HS_EC_EVAL_EVEN_FINAL2_XISOG] = { "ec_eval_even.final2_xisog", SQISIGN_HS_VERIFY_CHALLENGE_EVAL_EVEN, 4 },
    [SQISIGN_HS_EC_EVAL_EVEN_FINAL2_XEVAL] = { "ec_eval_even.final2_xeval", SQISIGN_HS_VERIFY_CHALLENGE_EVAL_EVEN, 4 },
    [SQISIGN_HS_EC_EVAL_EVEN_TO_AC] = { "ec_eval_even.to_AC", SQISIGN_HS_VERIFY_CHALLENGE_EVAL_EVEN, 4 },

    [SQISIGN_HS_I2I_ROOT] = { "ideal_to_isogeny.total", HS_PARENT_NONE, 0 },
    [SQISIGN_HS_I2I_QLAPOTI] = { "i2i.qlapoti", SQISIGN_HS_I2I_ROOT, 1 },
    [SQISIGN_HS_I2I_THETA_NORMALIZE] = { "i2i.theta_normalize", SQISIGN_HS_I2I_ROOT, 1 },
    [SQISIGN_HS_I2I_BETA1_SETUP] = { "i2i.beta1_setup", SQISIGN_HS_I2I_ROOT, 1 },
    [SQISIGN_HS_I2I_BETA2_SETUP] = { "i2i.beta2_setup", SQISIGN_HS_I2I_ROOT, 1 },
    [SQISIGN_HS_I2I_BASIS_SCALAR] = { "i2i.basis_scalar", SQISIGN_HS_I2I_ROOT, 1 },
    [SQISIGN_HS_I2I_THETA_BASIS_APPLY] = { "i2i.theta_basis_apply", SQISIGN_HS_I2I_ROOT, 1 },
    [SQISIGN_HS_I2I_BETA_BASIS_APPLY] = { "i2i.beta_basis_apply", SQISIGN_HS_I2I_ROOT, 1 },
    [SQISIGN_HS_I2I_WEIL_BEFORE_CHAIN] = { "i2i.weil_before_chain", SQISIGN_HS_I2I_ROOT, 1 },
    [SQISIGN_HS_I2I_THETA_CHAIN] = { "i2i.theta_chain", SQISIGN_HS_I2I_ROOT, 1 },
    [SQISIGN_HS_I2I_FINAL_SELECT] = { "i2i.final_select", SQISIGN_HS_I2I_ROOT, 1 },
    [SQISIGN_HS_I2I_ARBITRARY_INIT] = { "i2i.wrapper_init", SQISIGN_HS_I2I_ROOT, 1 },
    [SQISIGN_HS_I2I_ARBITRARY_CORE] = { "i2i.wrapper_core", SQISIGN_HS_I2I_ROOT, 1 },
    [SQISIGN_HS_I2I_ARBITRARY_FINALIZE] = { "i2i.wrapper_finalize", SQISIGN_HS_I2I_ROOT, 1 },

    [SQISIGN_HS_THETA_CHAIN_ROOT] = { "theta_chain.total", HS_PARENT_NONE, 0 },
    [SQISIGN_HS_THETA_LIFT_BASIS] = { "theta.lift_basis", SQISIGN_HS_THETA_CHAIN_ROOT, 1 },
    [SQISIGN_HS_THETA_INIT_DOUBLINGS] = { "theta.init_doublings", SQISIGN_HS_THETA_CHAIN_ROOT, 1 },
    [SQISIGN_HS_THETA_GLUING_COMPUTE] = { "theta.gluing_compute", SQISIGN_HS_THETA_CHAIN_ROOT, 1 },
    [SQISIGN_HS_THETA_GLUING_EVAL_POINTS] = { "theta.gluing_eval_points", SQISIGN_HS_THETA_CHAIN_ROOT, 1 },
    [SQISIGN_HS_THETA_GLUING_PUSH_KERNEL] = { "theta.gluing_push_kernel", SQISIGN_HS_THETA_CHAIN_ROOT, 1 },
    [SQISIGN_HS_THETA_PRECOMPUTATION] = { "theta.precomputation", SQISIGN_HS_THETA_CHAIN_ROOT, 1 },
    [SQISIGN_HS_THETA_LOOP_DOUBLINGS] = { "theta.loop_doublings", SQISIGN_HS_THETA_CHAIN_ROOT, 1 },
    [SQISIGN_HS_THETA_LOOP_PRECOMPUTE_LAZY] = { "theta.loop_precompute_lazy", SQISIGN_HS_THETA_LOOP_DOUBLINGS, 2 },
    [SQISIGN_HS_THETA_LOOP_DOUBLE_CORE] = { "theta.loop_double_core", SQISIGN_HS_THETA_LOOP_DOUBLINGS, 2 },
    [SQISIGN_HS_THETA_LOOP_STEP_COMPUTE] = { "theta.loop_step_compute", SQISIGN_HS_THETA_CHAIN_ROOT, 1 },
    [SQISIGN_HS_THETA_LOOP_EVAL_POINTS] = { "theta.loop_eval_points", SQISIGN_HS_THETA_CHAIN_ROOT, 1 },
    [SQISIGN_HS_THETA_LOOP_PUSH_KERNEL] = { "theta.loop_push_kernel", SQISIGN_HS_THETA_CHAIN_ROOT, 1 },
    [SQISIGN_HS_THETA_FINAL_SMALL_STEPS] = { "theta.final_small_steps", SQISIGN_HS_THETA_CHAIN_ROOT, 1 },
    [SQISIGN_HS_THETA_SPLITTING_COMPUTE] = { "theta.splitting_compute", SQISIGN_HS_THETA_CHAIN_ROOT, 1 },
    [SQISIGN_HS_THETA_PRODUCT_TO_ELLIPTIC] = { "theta.product_to_elliptic", SQISIGN_HS_THETA_CHAIN_ROOT, 1 },
    [SQISIGN_HS_THETA_FINAL_EVAL] = { "theta.final_eval", SQISIGN_HS_THETA_CHAIN_ROOT, 1 },

    [SQISIGN_HS_QLAPOTI_ROOT] = { "qlapoti.total", HS_PARENT_NONE, 0 },
    [SQISIGN_HS_QLAPOTI_INIT_SHORT_REDUCE] = { "qlapoti.init_short_reduce", SQISIGN_HS_QLAPOTI_ROOT, 1 },
    [SQISIGN_HS_QLAPOTI_ALPHA] = { "qlapoti.alpha", SQISIGN_HS_QLAPOTI_ROOT, 1 },
    [SQISIGN_HS_QLAPOTI_COMPUTE_M] = { "qlapoti.compute_m", SQISIGN_HS_QLAPOTI_ROOT, 1 },
    [SQISIGN_HS_QLAPOTI_TARGET] = { "qlapoti.target", SQISIGN_HS_QLAPOTI_ROOT, 1 },
    [SQISIGN_HS_QLAPOTI_LATTICE] = { "qlapoti.lattice", SQISIGN_HS_QLAPOTI_ROOT, 1 },
    [SQISIGN_HS_QLAPOTI_CLOSE_VECTOR] = { "qlapoti.close_vector", SQISIGN_HS_QLAPOTI_ROOT, 1 },
    [SQISIGN_HS_QLAPOTI_CVP_CONDITION] = { "qlapoti.cvp_condition", SQISIGN_HS_QLAPOTI_ROOT, 1 },
    [SQISIGN_HS_QLAPOTI_COND_SETUP] = { "cvp.setup", SQISIGN_HS_QLAPOTI_CVP_CONDITION, 2 },
    [SQISIGN_HS_QLAPOTI_COND_MOD] = { "cvp.mod_condition", SQISIGN_HS_QLAPOTI_CVP_CONDITION, 2 },
    [SQISIGN_HS_QLAPOTI_COND_CORNACCHIA] = { "cvp.cornacchia", SQISIGN_HS_QLAPOTI_CVP_CONDITION, 2 },
    [SQISIGN_HS_QLAPOTI_COND_OUTPUT] = { "cvp.output", SQISIGN_HS_QLAPOTI_CVP_CONDITION, 2 },
    [SQISIGN_HS_QLAPOTI_ENCODING_GAMMAS] = { "qlapoti.encoding_gammas", SQISIGN_HS_QLAPOTI_ROOT, 1 },
    [SQISIGN_HS_QLAPOTI_REP_ORIGINAL] = { "qlapoti.rep_original", SQISIGN_HS_QLAPOTI_ROOT, 1 },
    [SQISIGN_HS_QLAPOTI_REP_SWAPPED] = { "qlapoti.rep_swapped", SQISIGN_HS_QLAPOTI_ROOT, 1 },
    [SQISIGN_HS_QLAPOTI_CLEANUP] = { "qlapoti.cleanup", SQISIGN_HS_QLAPOTI_ROOT, 1 },
};

static const char *const stat_names[SQISIGN_STAT_COUNT] = {
    [SQISIGN_STAT_THETA_CHAIN_N] = "theta.chain.n",
    [SQISIGN_STAT_THETA_CHAIN_EXTRA_TORSION] = "theta.chain.extra_torsion",
    [SQISIGN_STAT_THETA_CHAIN_NUM_POINTS] = "theta.chain.numP",
    [SQISIGN_STAT_THETA_INIT_DBL_STEPS] = "theta.init_dbl_steps",
    [SQISIGN_STAT_THETA_LOOP_DBL_STEPS] = "theta.loop_dbl_steps",
    [SQISIGN_STAT_THETA_LOOP_PUSH_KERNEL_POINTS] = "theta.loop_push_kernel_points",
    [SQISIGN_STAT_THETA_LOOP_OUTPUT_EVAL_POINTS] = "theta.loop_output_eval_points",
    [SQISIGN_STAT_THETA_FINAL_EVAL_POINTS] = "theta.final_eval_points",
    [SQISIGN_STAT_THETA_FINAL_SMALL_STEPS_USED] = "theta.final_small_steps_used",
    [SQISIGN_STAT_I2I_FINAL_SELECT_TOTAL] = "i2i.final_select.total",
    [SQISIGN_STAT_I2I_FINAL_SELECT_E2] = "i2i.final_select.e2",
    [SQISIGN_STAT_I2I_BASIS_SCALAR_CALLS] = "i2i.basis_scalar.calls",
    [SQISIGN_STAT_I2I_BASIS_SCALAR_POWER2] = "i2i.basis_scalar.power2",
    [SQISIGN_STAT_I2I_BASIS_SCALAR_EXP] = "i2i.basis_scalar.exp",
    [SQISIGN_STAT_I2I_ENDO_CALLS] = "i2i.endo.calls",
    [SQISIGN_STAT_I2I_ENDO_F] = "i2i.endo.f",
    [SQISIGN_STAT_I2I_ENDO_DENOM_ONE] = "i2i.endo.denom_one",
    [SQISIGN_STAT_I2I_ENDO_DENOM_TWO] = "i2i.endo.denom_two",
    [SQISIGN_STAT_I2I_ENDO_ZERO_COORDS] = "i2i.endo.zero_coords",
    [SQISIGN_STAT_AUX_SAMPLE_PRIME_CALLS] = "ideal_sample.prime_calls",
    [SQISIGN_STAT_AUX_SAMPLE_NONPRIME_CALLS] = "ideal_sample.nonprime_calls",
    [SQISIGN_STAT_AUX_SAMPLE_PRIME_GEN_TRIES] = "ideal_sample.prime_gen_tries",
    [SQISIGN_STAT_AUX_SAMPLE_RERAND_TRIES] = "ideal_sample.rerand_tries",
    [SQISIGN_STAT_TATE_CALLS] = "basis_change.tate_calls",
    [SQISIGN_STAT_TATE_INVERT_CALLS] = "basis_change.tate_invert_calls",
    [SQISIGN_STAT_TATE_F] = "basis_change.f",
    [SQISIGN_STAT_EC_EVAL_EVEN_LEN] = "ec_eval_even.len",
    [SQISIGN_STAT_EC_EVAL_EVEN_LEN_POINTS] = "ec_eval_even.len_points",
    [SQISIGN_STAT_EC_EVAL_EVEN_SPLIT_DBL] = "ec_eval_even.split_dbl",
    [SQISIGN_STAT_EC_EVAL_EVEN_4ISOG_STEPS] = "ec_eval_even.4isog_steps",
};

void
sqisign_hotspot_reset(void)
{
    memset(hotspot_cycles, 0, sizeof(hotspot_cycles));
    memset(hotspot_calls, 0, sizeof(hotspot_calls));
    memset(stat_sum, 0, sizeof(stat_sum));
    memset(stat_count, 0, sizeof(stat_count));
    memset(stat_max, 0, sizeof(stat_max));
}

void
sqisign_hotspot_add(sqisign_hotspot_id_t id, uint64_t cycles)
{
    if ((unsigned)id >= SQISIGN_HS_COUNT)
        return;
    hotspot_cycles[id] += cycles;
    hotspot_calls[id] += 1;
}

void
sqisign_stat_add(sqisign_stat_id_t id, uint64_t value)
{
    if ((unsigned)id >= SQISIGN_STAT_COUNT)
        return;
    stat_sum[id] += value;
    stat_count[id] += 1;
    if (value > stat_max[id])
        stat_max[id] = value;
}

void
sqisign_hotspot_report(const char *phase, size_t runs, uint64_t total_cycles)
{
    printf("  hotspots for %s (share columns: parent / total, threshold to expand: 15%%)\n", phase);
    printf("  %-38s | avg cycles | calls/run | parent %% | total %%\n", "region");
    for (int i = 0; i < SQISIGN_HS_COUNT; ++i) {
        if (!hotspot_cycles[i])
            continue;

        int parent = hotspot_defs[i].parent;
        uint64_t parent_cycles = (parent >= 0 && hotspot_cycles[parent]) ? hotspot_cycles[parent] : total_cycles;
        double parent_share = parent_cycles ? 100.0 * (double)hotspot_cycles[i] / (double)parent_cycles : 0.0;
        double total_share = total_cycles ? 100.0 * (double)hotspot_cycles[i] / (double)total_cycles : 0.0;
        int indent = hotspot_defs[i].depth * 2;
        printf("  %*s%-*s | %10" PRIu64 " | %9.3f | %8.2f | %7.2f\n",
               indent,
               "",
               38 - indent,
               hotspot_defs[i].name,
               hotspot_cycles[i] / runs,
               (double)hotspot_calls[i] / (double)runs,
               parent_share,
               total_share);
    }
    printf("  behavior counters for %s\n", phase);
    printf("  %-38s | count/run | avg value | max value\n", "counter");
    for (int i = 0; i < SQISIGN_STAT_COUNT; ++i) {
        if (!stat_count[i])
            continue;
        printf("  %-38s | %9.3f | %9.3f | %9" PRIu64 "\n",
               stat_names[i],
               (double)stat_count[i] / (double)runs,
               (double)stat_sum[i] / (double)stat_count[i],
               stat_max[i]);
    }
}
#endif

#if defined(ENABLE_SIGN)
SQISIGN_API
int
sqisign_keypair(unsigned char *pk, unsigned char *sk)
{
    SQISIGN_HOTSPOT_DECL(hs_api);
    int ret = 0;
    secret_key_t skt;
    public_key_t pkt = { 0 };
    SQISIGN_HOTSPOT_TIME(SQISIGN_HS_API_KEYPAIR_INIT, secret_key_init(&skt));

    SQISIGN_HOTSPOT_TIME(SQISIGN_HS_API_KEYPAIR_PROTOCOL, ret = !protocols_keygen(&pkt, &skt));

    SQISIGN_HOTSPOT_TIME(SQISIGN_HS_API_KEYPAIR_SERIALIZE, {
        secret_key_to_bytes(sk, &skt, &pkt);
        public_key_to_bytes(pk, &pkt);
    });
    SQISIGN_HOTSPOT_TIME(SQISIGN_HS_API_KEYPAIR_FINALIZE, secret_key_finalize(&skt));
    SQISIGN_HOTSPOT_RECORD(SQISIGN_HS_API_KEYPAIR, hs_api);
    return ret;
}

SQISIGN_API
int
sqisign_sign(unsigned char *sm,
             unsigned long long *smlen,
             const unsigned char *m,
             unsigned long long mlen,
             const unsigned char *sk)
{
    SQISIGN_HOTSPOT_DECL(hs_api);
    int ret = 0;
    secret_key_t skt;
    public_key_t pkt = { 0 };
    signature_t sigt;
    SQISIGN_HOTSPOT_TIME(SQISIGN_HS_API_SIGN_INIT_DECODE, {
        secret_key_init(&skt);
        secret_key_from_bytes(&skt, &pkt, sk);
    });

    SQISIGN_HOTSPOT_TIME(SQISIGN_HS_API_SIGN_MESSAGE_COPY, memmove(sm + SIGNATURE_BYTES, m, mlen));

    SQISIGN_HOTSPOT_TIME(SQISIGN_HS_API_SIGN_PROTOCOL,
                         ret = !protocols_sign(&sigt, &pkt, &skt, sm + SIGNATURE_BYTES, mlen));
    if (ret != 0) {
        *smlen = 0;
        goto err;
    }

    SQISIGN_HOTSPOT_TIME(SQISIGN_HS_API_SIGN_SERIALIZE, signature_to_bytes(sm, &sigt));
    *smlen = SIGNATURE_BYTES + mlen;

err:
    SQISIGN_HOTSPOT_TIME(SQISIGN_HS_API_SIGN_FINALIZE, secret_key_finalize(&skt));
    SQISIGN_HOTSPOT_RECORD(SQISIGN_HS_API_SIGN, hs_api);
    return ret;
}
#endif

SQISIGN_API
int
sqisign_open(unsigned char *m,
             unsigned long long *mlen,
             const unsigned char *sm,
             unsigned long long smlen,
             const unsigned char *pk)
{
    SQISIGN_HOTSPOT_DECL(hs_api);
    int ret = 0;
    public_key_t pkt = { 0 };
    signature_t sigt;

    SQISIGN_HOTSPOT_TIME(SQISIGN_HS_API_OPEN_DECODE, {
        public_key_from_bytes(&pkt, pk);
        signature_from_bytes(&sigt, sm);
    });

    SQISIGN_HOTSPOT_TIME(SQISIGN_HS_API_OPEN_PROTOCOL,
                         ret = !protocols_verify(&sigt, &pkt, sm + SIGNATURE_BYTES, smlen - SIGNATURE_BYTES));

    if (!ret) {
        *mlen = smlen - SIGNATURE_BYTES;
        SQISIGN_HOTSPOT_TIME(SQISIGN_HS_API_OPEN_MESSAGE_COPY, memmove(m, sm + SIGNATURE_BYTES, *mlen));
    } else {
        *mlen = 0;
        SQISIGN_HOTSPOT_TIME(SQISIGN_HS_API_OPEN_MESSAGE_COPY, memset(m, 0, smlen - SIGNATURE_BYTES));
    }

    SQISIGN_HOTSPOT_RECORD(SQISIGN_HS_API_OPEN, hs_api);
    return ret;
}

SQISIGN_API
int
sqisign_verify(const unsigned char *m,
               unsigned long long mlen,
               const unsigned char *sig,
               unsigned long long siglen,
               const unsigned char *pk)
{

    int ret = 0;
    public_key_t pkt = { 0 };
    signature_t sigt;

    public_key_from_bytes(&pkt, pk);
    signature_from_bytes(&sigt, sig);

    ret = !protocols_verify(&sigt, &pkt, m, mlen);

    return ret;
}
