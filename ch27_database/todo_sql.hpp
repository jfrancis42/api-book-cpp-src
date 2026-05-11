#pragma once
#include <string>

// Pure SQL string builders — no database dependency, fully unit-testable.

std::string sql_create_table();
std::string sql_insert();          // parameterised: $1=text
std::string sql_select_all();
std::string sql_select_by_id();    // parameterised: $1=id
std::string sql_update_done();     // parameterised: $1=done, $2=id
std::string sql_delete_by_id();    // parameterised: $1=id
