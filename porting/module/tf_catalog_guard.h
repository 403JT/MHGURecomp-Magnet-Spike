/* G1 staged safety boundaries. GPL-3.0-or-later. */
#pragma once
#include <stdint.h>
enum tf_g1_check { TF_G1_OK, TF_G1_BAD_ABI, TF_G1_BAD_ID, TF_G1_BAD_LEVEL,
                   TF_G1_UNREADY, TF_G1_LOCKED, TF_G1_NO_MONEY, TF_G1_NO_ITEMS };
struct tf_g1_quote {
    unsigned family,level,money,price,unlocks_passed;
    unsigned item_owned[4];
};
unsigned tf_g1_entry_ready(const void *entry);
unsigned tf_g1_recipe_preflight(const void *row,unsigned kind,const struct tf_g1_quote *q);
unsigned tf_g1_transaction_commit_ready(void);
unsigned tf_g1_build_quote(unsigned kind,unsigned family,unsigned level,void *out48);
int tf_g1_transact(uint32_t *r,unsigned kind);
int tf_g1_consume_success_token(const void *ctx);
int wp_L2_G1_QUEST_COUNTER_c(uint32_t *r);
int wp_L2_G1_RECEIVE_HUNTER_c(uint32_t *r);
int wp_L2_G1_RECEIVE_PROWLER_c(uint32_t *r);
int wp_L2_G1_SELL_TRANSACTION_c(uint32_t *r);
int wp_L2_G1_FORGE_TRANSACTION_c(uint32_t *r);
int wp_L2_G1_UPGRADE_TRANSACTION_c(uint32_t *r);
int wp_L2_G1_FORGE_EQUIP_GATE_c(uint32_t *r);
int wp_L2_G1_UPGRADE_MILESTONE_c(uint32_t *r);
