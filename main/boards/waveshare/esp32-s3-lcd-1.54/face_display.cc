#include "face_display.h"

#include "application.h"
#include "assets/lang_config.h"
#include "board.h"
#include "device_state.h"
#include "display/lvgl_display/lvgl_theme.h"

#include <esp_log.h>
#include <wifi_manager.h>

#include <cstdio>
#include <cstring>
#include <ctime>

#define TAG "FaceDisplay"

LV_FONT_DECLARE(font_noto_sans_basic_30_4);

namespace {
constexpr uint32_t kBg = 0x07090C;
constexpr uint32_t kEye = 0xE8EEF5;
constexpr uint32_t kPupil = 0x1B2430;
constexpr uint32_t kAccent = 0x7ED0FF;
constexpr uint32_t kBlush = 0xF4A0B5;
constexpr uint32_t kTear = 0x6EC8FF;
constexpr uint32_t kHint = 0xF0C36A;
constexpr int kBlinkPeriodMs = 3200;
constexpr int kDizzyMs = 2000;

lv_obj_t* MakeBox(lv_obj_t* parent, int w, int h, uint32_t color, int radius) {
    lv_obj_t* obj = lv_obj_create(parent);
    lv_obj_set_size(obj, w, h);
    lv_obj_set_style_radius(obj, radius, 0);
    lv_obj_set_style_bg_color(obj, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(obj, 0, 0);
    lv_obj_set_style_pad_all(obj, 0, 0);
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    return obj;
}

void HideIf(lv_obj_t* obj) {
    if (obj != nullptr) {
        lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
    }
}

bool TimeIsSynced() {
    time_t now = time(nullptr);
    struct tm tm_now = {};
    localtime_r(&now, &tm_now);
    return tm_now.tm_year >= (2025 - 1900);
}
}  // namespace

FaceDisplay::FaceDisplay(esp_lcd_panel_io_handle_t panel_io, esp_lcd_panel_handle_t panel,
                         int width, int height, int offset_x, int offset_y, bool mirror_x,
                         bool mirror_y, bool swap_xy)
    : SpiLcdDisplay(panel_io, panel, width, height, offset_x, offset_y, mirror_x, mirror_y,
                    swap_xy) {}

FaceDisplay::~FaceDisplay() {
    if (blink_timer_ != nullptr) {
        lv_timer_delete(blink_timer_);
    }
    if (clock_timer_ != nullptr) {
        lv_timer_delete(clock_timer_);
    }
    if (dizzy_timer_ != nullptr) {
        lv_timer_delete(dizzy_timer_);
    }
    if (hint_timer_ != nullptr) {
        lv_timer_delete(hint_timer_);
    }
}

void FaceDisplay::SetupUI() {
    if (setup_ui_called_) {
        ESP_LOGW(TAG, "SetupUI() called multiple times, skipping duplicate call");
        return;
    }

    SpiLcdDisplay::SetupUI();

    {
        DisplayLockGuard lock(this);
        HideStockChrome();
        CreateFacePage();
        CreateClockPage();
        ApplyFace(FaceId::kNeutral);
        ApplyPage(false);
        blink_timer_ = lv_timer_create(OnBlinkTimer, kBlinkPeriodMs, this);
        clock_timer_ = lv_timer_create(OnClockTimer, 1000, this);
        dizzy_timer_ = lv_timer_create(OnDizzyTimer, kDizzyMs, this);
        lv_timer_pause(dizzy_timer_);
        hint_timer_ = lv_timer_create(OnHintTimer, 3000, this);
        lv_timer_pause(hint_timer_);
    }
    ESP_LOGI(TAG, "Face UI ready");
}

void FaceDisplay::HideStockChrome() {
    HideIf(container_);
    HideIf(emoji_box_);
    HideIf(emoji_label_);
    HideIf(emoji_image_);
    HideIf(preview_image_);
    HideIf(top_bar_);
    HideIf(bottom_bar_);
    HideIf(low_battery_popup_);
    HideIf(status_label_);
    if (status_bar_ != nullptr) {
        lv_obj_add_flag(status_bar_, LV_OBJ_FLAG_HIDDEN);
    }

    auto* screen = lv_screen_active();
    lv_obj_set_style_bg_color(screen, lv_color_hex(kBg), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
}

void FaceDisplay::CreateFacePage() {
    auto* screen = lv_screen_active();
    auto* theme = static_cast<LvglTheme*>(current_theme_);
    auto* text_font = theme->text_font()->font();

    face_page_ = lv_obj_create(screen);
    lv_obj_set_size(face_page_, width_, height_);
    lv_obj_set_style_bg_color(face_page_, lv_color_hex(kBg), 0);
    lv_obj_set_style_bg_opa(face_page_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(face_page_, 0, 0);
    lv_obj_set_style_pad_all(face_page_, 0, 0);
    lv_obj_set_style_radius(face_page_, 0, 0);
    lv_obj_clear_flag(face_page_, LV_OBJ_FLAG_SCROLLABLE);

    hint_label_ = lv_label_create(face_page_);
    lv_obj_set_width(hint_label_, width_ - 16);
    lv_label_set_long_mode(hint_label_, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_set_style_text_align(hint_label_, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(hint_label_, lv_color_hex(kHint), 0);
    lv_obj_set_style_text_font(hint_label_, text_font, 0);
    lv_label_set_text(hint_label_, "");
    lv_obj_align(hint_label_, LV_ALIGN_TOP_MID, 0, 6);
    lv_obj_add_flag(hint_label_, LV_OBJ_FLAG_HIDDEN);

    left_brow_ = MakeBox(face_page_, 36, 6, kEye, 3);
    right_brow_ = MakeBox(face_page_, 36, 6, kEye, 3);
    left_eye_ = MakeBox(face_page_, 58, 78, kEye, 28);
    right_eye_ = MakeBox(face_page_, 58, 78, kEye, 28);
    left_pupil_ = MakeBox(left_eye_, 18, 28, kPupil, 9);
    right_pupil_ = MakeBox(right_eye_, 18, 28, kPupil, 9);
    lv_obj_center(left_pupil_);
    lv_obj_center(right_pupil_);
    tear_left_ = MakeBox(face_page_, 8, 16, kTear, 4);
    tear_right_ = MakeBox(face_page_, 8, 16, kTear, 4);
    blush_left_ = MakeBox(face_page_, 22, 10, kBlush, 5);
    blush_right_ = MakeBox(face_page_, 22, 10, kBlush, 5);
    mouth_ = MakeBox(face_page_, 28, 8, kEye, 4);

    caption_label_ = lv_label_create(face_page_);
    lv_obj_set_width(caption_label_, width_ - 20);
    lv_label_set_long_mode(caption_label_, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_align(caption_label_, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(caption_label_, lv_color_hex(kEye), 0);
    lv_obj_set_style_text_font(caption_label_, text_font, 0);
    lv_label_set_text(caption_label_, "");
    lv_obj_align(caption_label_, LV_ALIGN_BOTTOM_MID, 0, -10);
}

void FaceDisplay::CreateClockPage() {
    auto* screen = lv_screen_active();
    auto* theme = static_cast<LvglTheme*>(current_theme_);
    auto* text_font = theme->text_font()->font();

    clock_page_ = lv_obj_create(screen);
    lv_obj_set_size(clock_page_, width_, height_);
    lv_obj_set_style_bg_color(clock_page_, lv_color_hex(kBg), 0);
    lv_obj_set_style_bg_opa(clock_page_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(clock_page_, 0, 0);
    lv_obj_set_style_pad_all(clock_page_, 0, 0);
    lv_obj_set_style_radius(clock_page_, 0, 0);
    lv_obj_clear_flag(clock_page_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(clock_page_, LV_OBJ_FLAG_HIDDEN);

    clock_time_label_ = lv_label_create(clock_page_);
    lv_obj_set_style_text_font(clock_time_label_, &font_noto_sans_basic_30_4, 0);
    lv_obj_set_style_text_color(clock_time_label_, lv_color_hex(kEye), 0);
    lv_label_set_text(clock_time_label_, "--:--");
    lv_obj_align(clock_time_label_, LV_ALIGN_CENTER, 0, -28);

    clock_date_label_ = lv_label_create(clock_page_);
    lv_obj_set_style_text_font(clock_date_label_, text_font, 0);
    lv_obj_set_style_text_color(clock_date_label_, lv_color_hex(kAccent), 0);
    lv_label_set_text(clock_date_label_, "未校时");
    lv_obj_align(clock_date_label_, LV_ALIGN_CENTER, 0, 28);

    clock_week_label_ = lv_label_create(clock_page_);
    lv_obj_set_style_text_font(clock_week_label_, text_font, 0);
    lv_obj_set_style_text_color(clock_week_label_, lv_color_hex(kEye), 0);
    lv_label_set_text(clock_week_label_, "");
    lv_obj_align(clock_week_label_, LV_ALIGN_CENTER, 0, 54);

    clock_hint_label_ = lv_label_create(clock_page_);
    lv_obj_set_width(clock_hint_label_, width_ - 20);
    lv_obj_set_style_text_align(clock_hint_label_, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(clock_hint_label_, text_font, 0);
    lv_obj_set_style_text_color(clock_hint_label_, lv_color_hex(kHint), 0);
    lv_label_set_text(clock_hint_label_, "联网后自动校准");
    lv_obj_align(clock_hint_label_, LV_ALIGN_BOTTOM_MID, 0, -16);
}

void FaceDisplay::ApplyFace(FaceId face) {
    current_face_ = face;
    blinking_ = false;

    auto set_eye = [](lv_obj_t* eye, lv_obj_t* pupil, int w, int h, int radius, bool show_pupil) {
        lv_obj_set_size(eye, w, h);
        lv_obj_set_style_radius(eye, radius, 0);
        if (show_pupil) {
            lv_obj_clear_flag(pupil, LV_OBJ_FLAG_HIDDEN);
            lv_obj_center(pupil);
        } else {
            lv_obj_add_flag(pupil, LV_OBJ_FLAG_HIDDEN);
        }
    };

    HideIf(tear_left_);
    HideIf(tear_right_);
    HideIf(blush_left_);
    HideIf(blush_right_);
    lv_obj_clear_flag(left_brow_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(right_brow_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_bg_color(left_eye_, lv_color_hex(kEye), 0);
    lv_obj_set_style_bg_color(right_eye_, lv_color_hex(kEye), 0);
    lv_obj_set_style_transform_rotation(left_brow_, 0, 0);
    lv_obj_set_style_transform_rotation(right_brow_, 0, 0);

    int eye_w = 58;
    int eye_h = 78;
    int eye_r = 28;
    bool pupils = true;
    int mouth_w = 28;
    int mouth_h = 8;
    int pupil_dx = 0;
    int pupil_dy = 0;

    switch (face) {
        case FaceId::kHappy:
        case FaceId::kYum:
            eye_h = 28;
            eye_r = 14;
            pupils = false;
            mouth_w = 42;
            mouth_h = 16;
            break;
        case FaceId::kSad:
            eye_h = 64;
            pupil_dy = 10;
            mouth_w = 24;
            mouth_h = 6;
            break;
        case FaceId::kCry:
            eye_h = 64;
            pupil_dy = 10;
            mouth_w = 22;
            lv_obj_clear_flag(tear_left_, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(tear_right_, LV_OBJ_FLAG_HIDDEN);
            break;
        case FaceId::kAngry:
            eye_h = 50;
            mouth_w = 30;
            lv_obj_set_style_transform_rotation(left_brow_, 250, 0);
            lv_obj_set_style_transform_rotation(right_brow_, -250, 0);
            break;
        case FaceId::kSurprise:
            eye_w = 64;
            eye_h = 86;
            eye_r = 32;
            mouth_w = 18;
            mouth_h = 18;
            break;
        case FaceId::kLove:
            eye_h = 70;
            mouth_w = 26;
            mouth_h = 12;
            lv_obj_set_style_bg_color(left_eye_, lv_color_hex(0xFFD0DC), 0);
            lv_obj_set_style_bg_color(right_eye_, lv_color_hex(0xFFD0DC), 0);
            lv_obj_clear_flag(blush_left_, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(blush_right_, LV_OBJ_FLAG_HIDDEN);
            break;
        case FaceId::kShy:
            pupil_dy = 12;
            pupil_dx = -6;
            mouth_w = 18;
            lv_obj_clear_flag(blush_left_, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(blush_right_, LV_OBJ_FLAG_HIDDEN);
            break;
        case FaceId::kThink:
            pupil_dx = 10;
            pupil_dy = -12;
            mouth_w = 16;
            break;
        case FaceId::kWink:
            pupils = true;
            mouth_w = 30;
            break;
        case FaceId::kSleep:
            eye_h = 10;
            eye_r = 5;
            pupils = false;
            mouth_w = 20;
            HideIf(left_brow_);
            HideIf(right_brow_);
            break;
        case FaceId::kDizzy:
            eye_w = 54;
            eye_h = 54;
            eye_r = 8;
            pupils = false;
            mouth_w = 20;
            mouth_h = 20;
            break;
        case FaceId::kListen:
            eye_h = 84;
            mouth_w = 16;
            break;
        case FaceId::kSpeak:
            mouth_w = 22;
            mouth_h = 16;
            break;
        case FaceId::kNeutral:
        default:
            break;
    }

    set_eye(left_eye_, left_pupil_, eye_w, eye_h, eye_r, pupils && face != FaceId::kWink);
    set_eye(right_eye_, right_pupil_, face == FaceId::kWink ? 58 : eye_w,
            face == FaceId::kWink ? 10 : eye_h, face == FaceId::kWink ? 5 : eye_r,
            pupils && face != FaceId::kWink);
    if (face == FaceId::kWink) {
        lv_obj_clear_flag(left_pupil_, LV_OBJ_FLAG_HIDDEN);
    }

    lv_obj_align(left_eye_, LV_ALIGN_CENTER, -46, -18);
    lv_obj_align(right_eye_, LV_ALIGN_CENTER, 46, -18);
    lv_obj_align(left_brow_, LV_ALIGN_CENTER, -46, -68);
    lv_obj_align(right_brow_, LV_ALIGN_CENTER, 46, -68);
    lv_obj_align(left_pupil_, LV_ALIGN_CENTER, pupil_dx, pupil_dy);
    lv_obj_align(right_pupil_, LV_ALIGN_CENTER, pupil_dx, pupil_dy);
    lv_obj_align(tear_left_, LV_ALIGN_CENTER, -62, 28);
    lv_obj_align(tear_right_, LV_ALIGN_CENTER, 62, 28);
    lv_obj_align(blush_left_, LV_ALIGN_CENTER, -70, 22);
    lv_obj_align(blush_right_, LV_ALIGN_CENTER, 70, 22);
    lv_obj_set_size(mouth_, mouth_w, mouth_h);
    lv_obj_set_style_radius(mouth_, mouth_h / 2, 0);
    lv_obj_align(mouth_, LV_ALIGN_CENTER, 0, 52);

    ESP_LOGI(TAG, "face=%s", FaceIdName(face));
}

bool FaceDisplay::SetEmotion(const char* emotion) {
    if (!setup_ui_called_ || face_page_ == nullptr) {
        ESP_LOGW(TAG, "SetEmotion('%s') before UI ready", emotion ? emotion : "");
        return false;
    }
    if (emotion == nullptr) {
        return false;
    }
    FaceId mapped = MapServerEmotion(emotion);
    ESP_LOGI(TAG, "emotion '%s' -> %s", emotion, FaceIdName(mapped));
    DisplayLockGuard lock(this);
    restore_face_ = mapped;
    if (!dizzy_active_) {
        ApplyFace(mapped);
    }
    return true;
}

void FaceDisplay::SetChatMessage(const char* role, const char* content) {
    DisplayLockGuard lock(this);
    if (caption_label_ == nullptr) {
        return;
    }
    caption_ = content ? content : "";
    lv_label_set_text(caption_label_, caption_.c_str());
    RefreshCaptionVisibility();
    ESP_LOGD(TAG, "caption role=%s len=%u", role ? role : "",
             static_cast<unsigned>(caption_.size()));
}

void FaceDisplay::ClearChatMessages() { SetChatMessage("system", ""); }

void FaceDisplay::SetStatus(const char* status) {
    if (status == nullptr) {
        return;
    }
    ESP_LOGI(TAG, "status=%s", status);
    DisplayLockGuard lock(this);

    if (strcmp(status, Lang::Strings::LISTENING) == 0) {
        ApplyPage(false);
        status_hint_.clear();
        if (!dizzy_active_) {
            ApplyFace(FaceId::kListen);
        }
    } else if (strcmp(status, Lang::Strings::SPEAKING) == 0) {
        ApplyPage(false);
        status_hint_.clear();
        if (!dizzy_active_ && restore_face_ == FaceId::kNeutral) {
            ApplyFace(FaceId::kSpeak);
        }
    } else if (strcmp(status, Lang::Strings::STANDBY) == 0) {
        status_hint_.clear();
        if (!dizzy_active_) {
            ApplyFace(restore_face_);
        }
    } else if (strcmp(status, Lang::Strings::CONNECTING) == 0) {
        ApplyPage(false);
        status_hint_ = status;
    } else {
        // Boot, provisioning, and service errors stay visible as a top hint.
        status_hint_ = status;
    }
    RefreshHint();
}

void FaceDisplay::ShowNotification(const std::string& notification, int duration_ms) {
    ShowNotification(notification.c_str(), duration_ms);
}

void FaceDisplay::ShowNotification(const char* notification, int duration_ms) {
    DisplayLockGuard lock(this);
    notification_active_ = true;
    SetHint(notification);
    if (hint_timer_ != nullptr) {
        lv_timer_set_period(hint_timer_, duration_ms > 0 ? duration_ms : 3000);
        lv_timer_reset(hint_timer_);
        lv_timer_resume(hint_timer_);
    }
}

void FaceDisplay::UpdateStatusBar(bool update_all) {
    (void)update_all;
    DisplayLockGuard lock(this);
    RefreshHint();
    RefreshClock();
}

void FaceDisplay::SetPowerSaveMode(bool on) {
    SetChatMessage("system", "");
    SetEmotion(on ? "sleepy" : "neutral");
}

void FaceDisplay::TogglePage() {
    DisplayLockGuard lock(this);
    ApplyPage(!clock_page_visible_);
}

void FaceDisplay::ShowFacePage() {
    DisplayLockGuard lock(this);
    ApplyPage(false);
}

void FaceDisplay::ShowClockPage() {
    DisplayLockGuard lock(this);
    ApplyPage(true);
}

void FaceDisplay::ApplyPage(bool clock) {
    clock_page_visible_ = clock;
    if (clock) {
        HideIf(face_page_);
        if (clock_page_ != nullptr) {
            lv_obj_clear_flag(clock_page_, LV_OBJ_FLAG_HIDDEN);
        }
        RefreshClock();
        ESP_LOGI(TAG, "page=clock");
    } else {
        if (face_page_ != nullptr) {
            lv_obj_clear_flag(face_page_, LV_OBJ_FLAG_HIDDEN);
        }
        HideIf(clock_page_);
        RefreshCaptionVisibility();
        ESP_LOGI(TAG, "page=face");
    }
}

bool FaceDisplay::CanShowDizzy() const {
    auto state = Application::GetInstance().GetDeviceState();
    return state != kDeviceStateListening && state != kDeviceStateSpeaking &&
           state != kDeviceStateConnecting;
}

void FaceDisplay::ShowDizzy() {
    if (!CanShowDizzy()) {
        ESP_LOGI(TAG, "shake ignored in current state");
        return;
    }
    DisplayLockGuard lock(this);
    ApplyPage(false);
    dizzy_active_ = true;
    ApplyFace(FaceId::kDizzy);
    if (dizzy_timer_ != nullptr) {
        lv_timer_reset(dizzy_timer_);
        lv_timer_resume(dizzy_timer_);
    }
}

void FaceDisplay::RefreshHint() {
    if (notification_active_) {
        return;
    }
    auto& wifi = WifiManager::GetInstance();
    if (!status_hint_.empty()) {
        SetHint(status_hint_.c_str());
        return;
    }
    if (wifi.IsConfigMode()) {
        SetHint("配网模式");
        return;
    }
    if (!wifi.IsConnected()) {
        SetHint("未联网");
        return;
    }
    SetHint("");
}

void FaceDisplay::SetHint(const char* text) {
    if (hint_label_ == nullptr) {
        return;
    }
    if (text == nullptr || text[0] == '\0') {
        lv_label_set_text(hint_label_, "");
        lv_obj_add_flag(hint_label_, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_label_set_text(hint_label_, text);
    lv_obj_clear_flag(hint_label_, LV_OBJ_FLAG_HIDDEN);
}

void FaceDisplay::RefreshClock() {
    if (clock_time_label_ == nullptr) {
        return;
    }
    if (!TimeIsSynced()) {
        lv_label_set_text(clock_time_label_, "--:--");
        lv_label_set_text(clock_date_label_, "未校时");
        lv_label_set_text(clock_week_label_, "");
        lv_label_set_text(clock_hint_label_, "联网后自动校准");
        return;
    }

    time_t now = time(nullptr);
    struct tm tm_now = {};
    localtime_r(&now, &tm_now);
    char time_buf[8];
    char date_buf[32];
    strftime(time_buf, sizeof(time_buf), "%H:%M", &tm_now);
    strftime(date_buf, sizeof(date_buf), "%Y-%m-%d", &tm_now);
    static constexpr const char* kWeeks[] = {"星期日", "星期一", "星期二", "星期三",
                                             "星期四", "星期五", "星期六"};
    lv_label_set_text(clock_time_label_, time_buf);
    lv_label_set_text(clock_date_label_, date_buf);
    lv_label_set_text(clock_week_label_, kWeeks[tm_now.tm_wday % 7]);
    lv_label_set_text(clock_hint_label_, "");
}

void FaceDisplay::RefreshCaptionVisibility() {
    if (caption_label_ == nullptr) {
        return;
    }
    if (clock_page_visible_ || caption_.empty()) {
        lv_obj_add_flag(caption_label_, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_clear_flag(caption_label_, LV_OBJ_FLAG_HIDDEN);
    }
}

void FaceDisplay::OnBlinkTimer(lv_timer_t* timer) {
    auto* self = static_cast<FaceDisplay*>(lv_timer_get_user_data(timer));
    if (self == nullptr || self->clock_page_visible_ || self->dizzy_active_) {
        return;
    }
    if (self->current_face_ == FaceId::kSleep || self->current_face_ == FaceId::kWink ||
        self->current_face_ == FaceId::kHappy || self->current_face_ == FaceId::kYum) {
        return;
    }
    DisplayLockGuard lock(self);
    if (!self->blinking_) {
        self->blinking_ = true;
        lv_obj_set_height(self->left_eye_, 10);
        lv_obj_set_height(self->right_eye_, 10);
        lv_obj_add_flag(self->left_pupil_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(self->right_pupil_, LV_OBJ_FLAG_HIDDEN);
        lv_timer_set_period(timer, 140);
    } else {
        FaceId face = self->current_face_;
        self->ApplyFace(face);
        lv_timer_set_period(timer, kBlinkPeriodMs);
    }
}

void FaceDisplay::OnClockTimer(lv_timer_t* timer) {
    auto* self = static_cast<FaceDisplay*>(lv_timer_get_user_data(timer));
    if (self == nullptr) {
        return;
    }
    DisplayLockGuard lock(self);
    self->RefreshClock();
}

void FaceDisplay::OnDizzyTimer(lv_timer_t* timer) {
    auto* self = static_cast<FaceDisplay*>(lv_timer_get_user_data(timer));
    if (self == nullptr) {
        return;
    }
    DisplayLockGuard lock(self);
    self->dizzy_active_ = false;
    self->ApplyFace(self->restore_face_);
    lv_timer_pause(timer);
}

void FaceDisplay::OnHintTimer(lv_timer_t* timer) {
    auto* self = static_cast<FaceDisplay*>(lv_timer_get_user_data(timer));
    if (self == nullptr) {
        return;
    }
    DisplayLockGuard lock(self);
    self->notification_active_ = false;
    self->RefreshHint();
    lv_timer_pause(timer);
}
