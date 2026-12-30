// seeed_studio/indicator/main/ui/manual_entry_screen.c
// Purpose:
//   Implementation of ui/manual_entry_screen.h: one step per field, then hand them over.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather

#include "manual_entry_screen.h"

#include <string.h>
#include "lvgl.h"
#include "format/i18n.h"

// One step in the entry wizard, in the fixed order they're presented —
// also used as an index into kStepTitles/kStepIsPassword and by
// step_buffer()/step_buffer_size() to find each step's backing storage.
typedef enum {
    STEP_WIFI_SSID = 0,
    STEP_WIFI_PASSWORD,
    STEP_DEVICE_EUI,
    STEP_API_ID,
    STEP_API_KEY,
    STEP_COUNT, // not a real step — sentinel giving the total step count
} manual_entry_step_t;

// Header/placeholder text shown for each step, in STEP_COUNT order.
static const char *kStepTitles[STEP_COUNT] = {
    "Wi-Fi Network Name (SSID)",
    "Wi-Fi Password",
    "SenseCAP Device EUI",
    "SenseCAP Application ID",
    "SenseCAP API Key",
};

// Whether each step's textarea should mask its input
// (lv_textarea_set_password_mode()) — true for the two secret-shaped
// fields (Wi-Fi password, API key), false for the rest (SSID/EUI/API ID
// are meant to be visibly checkable while typing, same as any normal
// login form's username field).
static const bool kStepIsPassword[STEP_COUNT] = {false, true, false, false, true};

// What has been entered so far. Cleared by manual_entry_screen_show().
static manual_entry_t s_entry;

// The wizard's current step, in range [STEP_WIFI_SSID, STEP_API_KEY].
// STEP_WIFI_SSID until manual_entry_screen_show() or next_btn_cb()/
// back_btn_cb() change it.
static manual_entry_step_t s_current_step = STEP_WIFI_SSID;

// The screen object, recreated fresh by render_step() on every
// Back/Next tap (simpler than mutating one screen's children in place —
// matches this app's existing "rebuild rather than patch" pattern, e.g.
// ui/dashboard_tileview.c's own tile rebuilds). NULL until
// manual_entry_screen_show() runs.
static lv_obj_t *s_screen = NULL;
// The current step's single textarea — read back by
// save_current_step_text() before advancing/going back. NULL until
// render_step() first runs.
static lv_obj_t *s_textarea = NULL;
// What's wrong with what was entered, between the text field and the keyboard;
// empty if nothing is. NULL until render_step() first runs.
static lv_obj_t *s_message = NULL;

// The callbacks passed to the current manual_entry_screen_show() call.
// NULL until then.
static manual_entry_complete_cb_t s_on_complete = NULL;
static manual_entry_cancel_cb_t s_on_cancel = NULL;

// Forward declaration — render_step() and the button callbacks below
// call each other (Next/Back re-render the next/previous step).
static void render_step(void);

// Returns the backing buffer for `step`, and (via *out_size) its
// capacity in bytes — used by both save_current_step_text() (to copy
// the textarea's current text out) and render_step() (to pre-fill the
// textarea when returning to a step already visited).
// step: any manual_entry_step_t value other than STEP_COUNT.
// out_size: pointer to a size_t the buffer's capacity is written into;
// must not be NULL.
// Returns: a pointer to the corresponding field of s_entry, or NULL
// if `step` is STEP_COUNT or otherwise out of range (defensive — every
// real caller only ever passes a value from render_step()'s own
// s_current_step, which is kept in range by next_btn_cb()/back_btn_cb()).
static char *step_buffer(manual_entry_step_t step, size_t *out_size)
{
    switch (step) {
    case STEP_WIFI_SSID:
        *out_size = sizeof(s_entry.ssid);
        return s_entry.ssid;
    case STEP_WIFI_PASSWORD:
        *out_size = sizeof(s_entry.password);
        return s_entry.password;
    case STEP_DEVICE_EUI:
        *out_size = sizeof(s_entry.credentials.device_eui);
        return s_entry.credentials.device_eui;
    case STEP_API_ID:
        *out_size = sizeof(s_entry.credentials.api_id);
        return s_entry.credentials.api_id;
    case STEP_API_KEY:
        *out_size = sizeof(s_entry.credentials.api_key);
        return s_entry.credentials.api_key;
    default:
        *out_size = 0;
        return NULL;
    }
}

// Copies s_textarea's current text into s_current_step's backing buffer
// — called before advancing (Next) or retreating (Back) so a step's
// entry isn't lost when the wizard leaves it.
// Takes no arguments (reads s_textarea/s_current_step directly).
// Returns: nothing (void).
static void save_current_step_text(void)
{
    size_t buf_size = 0;
    char *buf = step_buffer(s_current_step, &buf_size);
    if (buf == NULL) {
        return;
    }
    const char *text = lv_textarea_get_text(s_textarea);
    strncpy(buf, text, buf_size - 1);
    buf[buf_size - 1] = '\0';
}

// Replaces the form with a "Connecting…" message, and hands what was entered
// to s_on_complete().
// Takes no arguments (reads s_entry directly).
// Returns: nothing (void).
static void submit(void)
{
    lv_obj_clean(s_screen);
    s_textarea = NULL;
    s_message = NULL;
    lv_obj_t *label = lv_label_create(s_screen);
    lv_obj_set_width(label, lv_pct(80));
    lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text_fmt(label, tr("Connecting to %s\xE2\x80\xA6"), s_entry.ssid);
    lv_obj_center(label);
    s_on_complete(&s_entry);
}

// LV_EVENT_CLICKED handler for the "Next"/"Submit" button — saves the
// current step's text, then either advances to the next step
// (re-rendering) or, on the final step, calls submit(). A required field
// left empty shows a message and stays on the step.
// e: the LVGL click event; unused.
// Returns: nothing (void) — matches lv_obj_add_event_cb()'s callback
// signature.
static void next_btn_cb(lv_event_t *e)
{
    (void)e;
    save_current_step_text();

    // Only the Wi-Fi password can be empty, for an open network. Without any
    // of the others the display could never show the station.
    size_t buf_size = 0;
    const char *buf = step_buffer(s_current_step, &buf_size);
    if (s_current_step != STEP_WIFI_PASSWORD && buf[0] == '\0') {
        lv_label_set_text(s_message, s_current_step == STEP_WIFI_SSID
                                         ? tr("SSID cannot be empty")
                                         : tr("Enter a device EUI of 16 digits and letters A to F, an Application ID and an API key."));
        return;
    }

    if (s_current_step == STEP_API_KEY) {
        submit();
        return;
    }

    s_current_step++;
    render_step();
}

// LV_EVENT_CLICKED handler for the "Back" button — saves the current
// step's text, then either retreats to the previous step (re-rendering)
// or, on the first step, invokes s_on_cancel().
// e: the LVGL click event; unused.
// Returns: nothing (void) — matches lv_obj_add_event_cb()'s callback
// signature.
static void back_btn_cb(lv_event_t *e)
{
    (void)e;
    save_current_step_text();

    if (s_current_step == STEP_WIFI_SSID) {
        if (s_on_cancel != NULL) {
            s_on_cancel();
        }
        return;
    }

    s_current_step--;
    render_step();
}

// (Re)builds s_screen's entire contents for s_current_step: a header row
// (Back button, step title, Next/Submit button), one textarea pre-filled
// with that step's already-entered text (if any), and an on-screen
// keyboard bound to it. Called once from manual_entry_screen_show() and
// again every time next_btn_cb()/back_btn_cb() change s_current_step —
// simpler than mutating one fixed set of widgets in place for each of
// the five differently-titled/differently-masked steps.
// Takes no arguments (reads s_screen/s_current_step directly).
// Returns: nothing (void).
static void render_step(void)
{
    lv_obj_clean(s_screen);

    lv_obj_t *header = lv_obj_create(s_screen);
    lv_obj_set_size(header, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_align(header, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_set_style_border_width(header, 0, 0);
    lv_obj_set_flex_flow(header, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(header, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t *back_btn = lv_btn_create(header);
    lv_obj_add_event_cb(back_btn, back_btn_cb, LV_EVENT_CLICKED, NULL);
    lv_label_set_text_fmt(lv_label_create(back_btn), LV_SYMBOL_LEFT " %s", tr("Back"));

    lv_obj_t *title_label = lv_label_create(header);
    lv_label_set_text(title_label, tr(kStepTitles[s_current_step]));

    lv_obj_t *next_btn = lv_btn_create(header);
    lv_obj_add_event_cb(next_btn, next_btn_cb, LV_EVENT_CLICKED, NULL);
    if (s_current_step == STEP_API_KEY) {
        lv_label_set_text(lv_label_create(next_btn), tr("Submit"));
    } else {
        lv_label_set_text_fmt(lv_label_create(next_btn), "%s " LV_SYMBOL_RIGHT, tr("Next"));
    }

    size_t buf_size = 0;
    char *buf = step_buffer(s_current_step, &buf_size);

    s_textarea = lv_textarea_create(s_screen);
    lv_obj_set_size(s_textarea, lv_pct(90), 50);
    lv_obj_align(s_textarea, LV_ALIGN_TOP_MID, 0, 60);
    lv_textarea_set_one_line(s_textarea, true);
    lv_textarea_set_password_mode(s_textarea, kStepIsPassword[s_current_step]);
    lv_textarea_set_placeholder_text(s_textarea, tr(kStepTitles[s_current_step]));
    if (buf != NULL) {
        lv_textarea_set_text(s_textarea, buf);
    }

    s_message = lv_label_create(s_screen);
    lv_obj_set_width(s_message, lv_pct(90));
    lv_label_set_long_mode(s_message, LV_LABEL_LONG_WRAP);
    lv_label_set_text(s_message, "");
    lv_obj_align(s_message, LV_ALIGN_TOP_MID, 0, 120);

    lv_obj_t *keyboard = lv_keyboard_create(s_screen);
    lv_obj_set_size(keyboard, lv_pct(100), lv_pct(55));
    lv_obj_align(keyboard, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_keyboard_set_textarea(keyboard, s_textarea);
}

// See manual_entry_screen.h for this function's full contract.
void manual_entry_screen_show(manual_entry_complete_cb_t on_complete, manual_entry_cancel_cb_t on_cancel)
{
    s_on_complete = on_complete;
    s_on_cancel = on_cancel;
    s_current_step = STEP_WIFI_SSID;
    memset(&s_entry, 0, sizeof(s_entry));

    s_screen = lv_obj_create(NULL);
    render_step();

    lv_scr_load(s_screen);
}

// See manual_entry_screen.h for this function's full contract.
void manual_entry_screen_show_failed(void)
{
    s_current_step = STEP_WIFI_SSID;
    render_step();
    lv_label_set_text_fmt(s_message, tr("Could not join %s."), s_entry.ssid);
}
