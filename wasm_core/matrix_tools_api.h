#pragma once

#ifdef __cplusplus
extern "C" {
#endif

const char *mt_gf2_matmul_json(const char *matrix_a_text, const char *matrix_b_text);
const char *mt_gf2_inv_json(const char *matrix_text);
const char *mt_gf2_pow_json(const char *matrix_text, const char *exponent_text);
const char *mt_gf2_det_json(const char *matrix_text);
const char *mt_gf2_branch_json(const char *matrix_text);
const char *mt_gf2m_element_to_json(const char *modulus_text, const char *element_text);
const char *mt_gf2m_generator_power_to_json(const char *modulus_text,
                                            const char *exponent_text);
const char *mt_gf2m_matrix_to_json(const char *modulus_text, const char *matrix_text);
const char *mt_low_xor_once_json(const char *matrix_text);
void mt_free_string(const char *ptr);

#ifdef __cplusplus
}
#endif
