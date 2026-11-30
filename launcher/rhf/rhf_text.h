#pragma once

// Interface texts of the Rhythm Heaven Fever launcher, in English and German.
namespace rhf {

struct Strings {
    const char* tagline;
    const char* home_title;
    const char* home_body;
    const char* home_button;
    const char* home_need;
    const char* ready_title;
    const char* ready_body;
    const char* play;
    const char* playing;
    const char* rebuild;
    const char* saves;
    const char* folder;
    const char* step_files;
    const char* step_setup;
    const char* step_build;
    const char* back;
    const char* next;
    const char* files_title;
    const char* files_body;
    const char* files_found;
    const char* files_scanning;
    const char* files_none;
    const char* files_browse_hint;
    const char* files_browse;
    const char* files_drop;
    const char* files_pick_hint;
    const char* disc_ok;
    const char* disc_region;
    const char* disc_other;
    const char* disc_unreadable;
    const char* check_title;
    const char* check_body;
    const char* check_low_space;
    const char* tools_title;
    const char* tools_ready;
    const char* tools_download;
    const char* setup_title;
    const char* setup_body;
    const char* setup_folder;
    const char* setup_change;
    const char* setup_shortcut;
    const char* setup_shortcut_detail;
    const char* setup_language;
    const char* setup_summary;
    const char* build_button;
    const char* build_title;
    const char* build_body;
    const char* build_remaining;
    const char* build_almost;
    const char* build_details;
    const char* build_hide;
    const char* build_cancel;
    const char* build_failed_title;
    const char* build_failed_body;
    const char* build_cancelled;
    const char* retry;
    const char* done_title;
    const char* done_body;
    const char* settings_title;
    const char* settings_language;
    const char* settings_install;
    const char* settings_open_folder;
    const char* settings_open_saves;
    const char* settings_rebuild;
    const char* settings_about;
    const char* settings_close;
    const char* about_body;
    const char* legal;
    const char* start_failed;
    const char* st_prepare;
    const char* st_verify;
    const char* st_extract;
    const char* st_check;
    const char* st_sdl;
    const char* st_translate;
    const char* st_dsp;
    const char* st_configure;
    const char* st_compile;
    const char* drop_title;
    const char* drop_body;
    const char* toggle_on;
    const char* toggle_off;
    const char* setup_folder_locked;
};

enum class Language { English, German };

void set_language(Language language);
Language language();
const Strings& tr();

}
