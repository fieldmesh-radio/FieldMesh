#pragma once

// FieldMesh 2.4: quick replies for direct messages on boards without a keyboard (M1, one button).
// The UI stays English; only these texts follow the setting "Replies" in the Messages menu
// (NodePrefs::quick_reply_lang, stored in "fm" as "qr_lang"). Header-only, shared with later UIs.

#define FM_QUICK_REPLY_COUNT 6
#define FM_QUICK_REPLY_LANGS 3

static const char* const FM_QUICK_REPLY_LANG_NAMES[FM_QUICK_REPLY_LANGS] = { "EN", "DE", "IT" };

static const char* const FM_QUICK_REPLIES[FM_QUICK_REPLY_LANGS][FM_QUICK_REPLY_COUNT] = {
  { "OK", "On my way", "Wait for me", "Where are you?", "At the meeting point", "Need help" },
  { "OK", "Bin unterwegs", "Wartet auf mich", "Wo bist du?", "Am Treffpunkt", "Brauche Hilfe" },
  { "OK", "Sto arrivando", "Aspettatemi", "Dove sei?", "Al punto d'incontro", "Serve aiuto" },
};

static inline const char* fmQuickReply(uint8_t lang, int i) {
  if (lang >= FM_QUICK_REPLY_LANGS) lang = 0;
  if (i < 0 || i >= FM_QUICK_REPLY_COUNT) return "";
  return FM_QUICK_REPLIES[lang][i];
}
