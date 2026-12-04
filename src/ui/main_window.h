#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <commctrl.h>

#include "../core/conflict_engine.h"
#include "../core/i18n.h"
#include "../core/mod_catalog.h"
#include "../core/planner.h"
#include "../core/release_info.h"
#include "../core/windhawk_cli_model.h"
#include "../win/win_icons.h"
#include "dialogs.h"
#include "theme.h"

#include <map>
#include <set>
#include <string>
#include <vector>

namespace cpl::ui {

struct AppStartupOptions {
    bool lang_overridden = false;
    i18n::Lang lang = i18n::Lang::IT;
    std::string windhawk_dir_override;
    bool allow_default_probe = true;
    bool start_log_collapsed = true; // Clean & beginner-friendly by default!
};

enum class SidebarFilter {
    All,
    Available,
    Installed,
    WithWarnings,
    Optional
};

class MainWindow {
public:
    explicit MainWindow(const AppStartupOptions& opts);
    ~MainWindow();

    MainWindow(const MainWindow&) = delete;
    MainWindow& operator=(const MainWindow&) = delete;

    bool create(HINSTANCE hinst, int show_cmd);
    HWND hwnd() const { return hwnd_; }

private:
    static LRESULT CALLBACK wnd_proc_static(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT wnd_proc(UINT msg, WPARAM wp, LPARAM lp);

    static LRESULT CALLBACK hover_btn_subclass(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp,
                                               UINT_PTR uid, DWORD_PTR ref);
    static LRESULT CALLBACK mod_list_subclass(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp,
                                              UINT_PTR uid, DWORD_PTR ref);

    void create_controls();
    void apply_fonts_and_icons();
    void destroy_mod_icons();
    void update_localized_labels();
    void layout(int cw, int ch);
    void paint_chrome(HDC hdc, int cw, int ch);
    void paint_mod_row(const DRAWITEMSTRUCT* dis);

    // State refresh & view updates
    void rebuild_analysis();
    void repopulate_list(bool preserve_focus = true);
    void toggle_mod_checked(const std::string& id);
    void update_detail_pane();
    void update_banner_controls();
    void update_action_bar_state();
    void update_status_bar(const std::string& left_msg = "");
    std::string focused_mod_id() const;
    std::vector<std::string> ordered_selected_ids() const;

    // Logging
    void append_log(const std::string& line);
    void set_log_expanded(bool expanded);
    void clear_log();
    void copy_log_to_clipboard();
    void save_log_to_file();

    // User actions
    void on_command(int id, int code);
    void on_preset_recommended_safe();
    void on_preset_all_applets();
    void on_clear_selection();
    void on_toggle_language(i18n::Lang new_lang);
    void on_apply_mods(const std::vector<std::string>& ids);
    void on_apply_selected();
    void on_install_single_focused();
    void on_export_script(bool as_powershell, const planner::InstallOptions* custom_opts = nullptr);
    void on_toggle_enable_focused();
    void on_remove_focused();
    void on_open_focused_url();
    void on_launch_focused_applet();
    void on_install_windhawk();
    void on_browse_windhawk_dir();
    void on_backup_export();
    void on_backup_restore();
    void on_relaunch_elevated();
    void on_cancel_worker();
    void on_add_companion_mod();

    // Async background workers (native Win32 CreateThread; zero std::thread)
    void set_busy(bool busy, const std::string& status_text = "", bool marquee = false);
    void start_refresh_worker();
    void start_plan_worker(const planner::ActionPlan& plan, bool continue_on_error, const std::string& op_title);
    void start_download_installer_worker(const InstallWindhawkChoice& choice);
    void start_backup_export_worker(const std::string& dest_file);
    void start_backup_import_worker(const std::string& src_file, bool overwrite, bool confirm_restart);
    void wait_and_cleanup_worker();

    void handle_worker_message(UINT msg, WPARAM wp, LPARAM lp);
    void prompt_uac_relaunch_if_needed(const std::string& reason);

    // Cached layout rects
    RECT rc_header_{};
    RECT rc_steps_{};
    RECT rc_sidebar_{};
    RECT rc_banner_{};
    RECT rc_preset_bar_{};
    RECT rc_list_card_{};
    RECT rc_detail_card_{};
    RECT rc_detail_hdr_{};
    RECT rc_action_bar_{};
    RECT rc_log_hdr_{};
    RECT rc_side_info_{};

    // Options & core state
    AppStartupOptions startup_;
    HINSTANCE hinst_ = nullptr;
    HWND hwnd_ = nullptr;
    Theme th_;
    i18n::Lang lang_ = i18n::Lang::IT;
    conflicts::HostEnvironment host_;
    cli::WindhawkInstall install_;
    std::map<std::string, cli::InstalledModState> installed_mods_;
    std::set<std::string> selected_ids_;
    std::vector<std::string> visible_mod_ids_;
    std::string focused_mod_id_;
    std::string search_query_;
    SidebarFilter filter_ = SidebarFilter::All;
    conflicts::AnalysisReport report_;
    bool log_expanded_ = false;
    bool show_tech_details_ = false;
    int hovered_row_ = -1;
    std::string log_buffer_;
    std::string last_status_msg_;
    std::string last_mod_list_err_;
    bool last_mod_list_needs_uac_ = false;
    std::string suggested_companion_id_;

    // Crisp canonical-size icons (16/24/32/48 px 1:1 native frames from shell32.dll .mun/System32
    // on Windows; authentic Win 7/8.1 UAC shield & Action Center flag from win7-action-center-recreation;
    // 3x supersampled GDI+ Aero vector fallbacks under Wine or if a system resource is absent).
    win::GdipIcon icon_app_hdr_;       // 48px scaled for header (exact native frame!)
    HICON hicon_app_big_ = nullptr;    // 32px for taskbar
    HICON hicon_app_small_ = nullptr;  // 16px for titlebar
    win::GdipIcon icon_shield_;        // 16px authentic UAC shield (1:1 native pixel-hinted)
    win::GdipIcon icon_banner_;        // 24px status/UAC banner icon
    win::GdipIcon icon_tool_install_;  // 16px sidebar shell32,-231
    win::GdipIcon icon_tool_backup_;   // 16px sidebar shell32,-16761
    win::GdipIcon icon_tool_restore_;  // 16px sidebar shell32,-16803
    win::GdipIcon icon_tool_export_;   // 16px sidebar shell32,-153
    win::GdipIcon icon_tool_browse_;   // 16px sidebar shell32,-5
    win::GdipIcon icon_tool_cpl_;      // 16px sidebar shell32,-22
    std::map<std::string, win::GdipIcon> mod_icons_28_; // 32px scaled list row icons (1:1 native!)
    std::map<std::string, win::GdipIcon> mod_icons_36_; // 48px scaled detail header icons (1:1 native!)

    // Hover state for owner-drawn buttons
    HWND hovered_btn_ = nullptr;

    // Background worker synchronization
    HANDLE worker_thread_ = nullptr;
    HANDLE cancel_event_ = nullptr;
    bool busy_ = false;
    std::string default_backup_dir_;

    // Header & Step bar controls
    HWND hBtnLangIT_ = nullptr;
    HWND hBtnLangEN_ = nullptr;
    HWND hBtnRefresh_ = nullptr;
    HWND hBtnAbout_ = nullptr;
    HWND hEditSearch_ = nullptr;

    // Streamlined Sidebar task links
    HWND hNavAll_ = nullptr;
    HWND hNavAvailable_ = nullptr;
    HWND hNavInstalled_ = nullptr;
    HWND hNavWarnings_ = nullptr;
    HWND hNavOptional_ = nullptr;

    HWND hToolInstallWh_ = nullptr;
    HWND hToolBackup_ = nullptr;
    HWND hToolRestore_ = nullptr;
    HWND hToolExport_ = nullptr;
    HWND hToolBrowseWh_ = nullptr;
    HWND hToolElevate_ = nullptr;
    HWND hToolOpenCpl_ = nullptr;

    // Banner buttons
    HWND hBtnBannerPrimary_ = nullptr;
    HWND hBtnBannerSecondary_ = nullptr;

    // One-click preset strip above list
    HWND hBtnPreSafe_ = nullptr;
    HWND hBtnPreApplets_ = nullptr;
    HWND hBtnPreClear_ = nullptr;

    // Owner-drawn spacious 2-line applet list
    HWND hList_ = nullptr;

    // Friendly Detail Card
    HWND hEditDetail_ = nullptr;
    HWND hChkTechDetails_ = nullptr;
    HWND hBtnModCompanion_ = nullptr;
    HWND hBtnModSingleInstall_ = nullptr;
    HWND hBtnModToggle_ = nullptr;
    HWND hBtnModRemove_ = nullptr;
    HWND hBtnModLaunch_ = nullptr;
    HWND hBtnModWeb_ = nullptr;

    // Primary action bar
    HWND hLblSelection_ = nullptr;
    HWND hProgress_ = nullptr;
    HWND hBtnApply_ = nullptr;
    HWND hBtnCancel_ = nullptr;

    // Collapsible technical CLI log drawer
    HWND hBtnLogToggle_ = nullptr;
    HWND hBtnLogCopy_ = nullptr;
    HWND hBtnLogSave_ = nullptr;
    HWND hBtnLogClear_ = nullptr;
    HWND hEditLog_ = nullptr;

    // Classic status bar
    HWND hStatus_ = nullptr;
};

} // namespace cpl::ui
