#ifndef FACE_DISPLAY_H
#define FACE_DISPLAY_H

#include "display/lcd_display.h"
#include "face_mapper.h"

#include <string>

class FaceDisplay : public SpiLcdDisplay {
public:
    FaceDisplay(esp_lcd_panel_io_handle_t panel_io, esp_lcd_panel_handle_t panel, int width,
                int height, int offset_x, int offset_y, bool mirror_x, bool mirror_y, bool swap_xy);
    ~FaceDisplay() override;

    void SetupUI() override;
    bool SetEmotion(const char* emotion) override;
    void SetChatMessage(const char* role, const char* content) override;
    void ClearChatMessages() override;
    void SetStatus(const char* status) override;
    void ShowNotification(const char* notification, int duration_ms = 3000) override;
    void ShowNotification(const std::string& notification, int duration_ms = 3000) override;
    void UpdateStatusBar(bool update_all = false) override;
    void SetPowerSaveMode(bool on) override;

    void TogglePage();
    void ShowFacePage();
    void ShowClockPage();
    bool IsClockPage() const { return clock_page_visible_; }
    void ShowDizzy();
    bool CanShowDizzy() const;

private:
    void HideStockChrome();
    void CreateFacePage();
    void CreateClockPage();
    void ApplyPage(bool clock);
    void ApplyFace(FaceId face);
    void RefreshHint();
    void RefreshClock();
    void RefreshCaptionVisibility();
    void SetHint(const char* text);
    static void OnBlinkTimer(lv_timer_t* timer);
    static void OnClockTimer(lv_timer_t* timer);
    static void OnDizzyTimer(lv_timer_t* timer);
    static void OnHintTimer(lv_timer_t* timer);

    lv_obj_t* face_page_ = nullptr;
    lv_obj_t* clock_page_ = nullptr;
    lv_obj_t* left_eye_ = nullptr;
    lv_obj_t* right_eye_ = nullptr;
    lv_obj_t* left_pupil_ = nullptr;
    lv_obj_t* right_pupil_ = nullptr;
    lv_obj_t* left_brow_ = nullptr;
    lv_obj_t* right_brow_ = nullptr;
    lv_obj_t* mouth_ = nullptr;
    lv_obj_t* blush_left_ = nullptr;
    lv_obj_t* blush_right_ = nullptr;
    lv_obj_t* tear_left_ = nullptr;
    lv_obj_t* tear_right_ = nullptr;
    lv_obj_t* caption_label_ = nullptr;
    lv_obj_t* hint_label_ = nullptr;
    lv_obj_t* clock_time_label_ = nullptr;
    lv_obj_t* clock_date_label_ = nullptr;
    lv_obj_t* clock_week_label_ = nullptr;
    lv_obj_t* clock_hint_label_ = nullptr;

    lv_timer_t* blink_timer_ = nullptr;
    lv_timer_t* clock_timer_ = nullptr;
    lv_timer_t* dizzy_timer_ = nullptr;
    lv_timer_t* hint_timer_ = nullptr;

    FaceId current_face_ = FaceId::kNeutral;
    FaceId restore_face_ = FaceId::kNeutral;
    bool clock_page_visible_ = false;
    bool blinking_ = false;
    bool dizzy_active_ = false;
    bool notification_active_ = false;
    std::string status_hint_;
    std::string caption_;
};

#endif  // FACE_DISPLAY_H
