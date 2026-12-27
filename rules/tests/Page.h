// The numbers of the page have at most three digits behind the point.
#ifndef SEPTIM_RULES_TESTS_PAGE_H
#define SEPTIM_RULES_TESTS_PAGE_H

#include "Check.h"
#include "septim/rules/Settings.h"

#include <cmath>

inline bool Like(float value, double page) { return std::fabs(static_cast<double>(value) - page) < 0.00051; }
#define CHECK_LIKE(value, page) check::Report(Like(value, page), #value, __FILE__, __LINE__, check::Values(value, page))

// The settings as the game has them.
inline const septim::rules::Settings GAME;

#endif
