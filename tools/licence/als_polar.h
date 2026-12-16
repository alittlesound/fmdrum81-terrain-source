// Copyright (c) 2026 alittlesound studios LLC.
// Released in this repository under the GNU GPL, version 3 or later (see LICENSE). SPDX-License-Identifier: GPL-3.0-or-later
// Polar (polar.sh) identifiers shared by every plug-in. Each plug-in's config.h adds the ID of its own
// License Keys benefit (ALS_POLAR_BENEFIT_LIVE / ALS_POLAR_BENEFIT_SANDBOX). Release and test builds ("<Name> (test)")
// both use the real store and share one licence file, so a computer with both installed uses one activation. Define
// ALS_POLAR_SANDBOX to build against Polar's sandbox instead (for testing the licence code with sandbox keys).
// These IDs are public (they're in every request); never put a Polar access token here or anywhere in a plug-in.
#pragma once

#define ALS_POLAR_API_LIVE "https://api.polar.sh"
#define ALS_POLAR_API_SANDBOX "https://sandbox-api.polar.sh"
#define ALS_POLAR_ORG_LIVE "70b5b033-d44f-46b4-8e37-54ba270b25dd"      // Settings -> General -> Identifiers in the Polar dashboard
#define ALS_POLAR_ORG_SANDBOX "fd434d76-d6f5-497e-a54f-32890c6c62ca"   // the same, in the sandbox organization

#if defined(ALS_POLAR_SANDBOX)
  #define ALS_POLAR_API ALS_POLAR_API_SANDBOX
  #define ALS_POLAR_ORG ALS_POLAR_ORG_SANDBOX
  #define ALS_POLAR_BENEFIT ALS_POLAR_BENEFIT_SANDBOX
  #define ALS_LICENCE_FILE_SUFFIX "-sandbox"
#else
  #define ALS_POLAR_API ALS_POLAR_API_LIVE
  #define ALS_POLAR_ORG ALS_POLAR_ORG_LIVE
  #define ALS_POLAR_BENEFIT ALS_POLAR_BENEFIT_LIVE
  #define ALS_LICENCE_FILE_SUFFIX ""
#endif
