#include "application.h"
#include "button.h"
#include "codecs/box_audio_codec.h"
#include "config.h"
#include "display/lcd_display.h"
#include "face_display.h"
#include "mcp_server.h"
#include "qmi8658.h"
#include "shake_detector.h"
#include "wifi_board.h"

#include <driver/i2c_master.h>
#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>
#include <esp_lcd_panel_vendor.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "assets/lang_config.h"
#include "iot_button.h"
#include "power_manager.h"
#include "power_save_timer.h"

#define TAG "waveshare_esp32_s3_lcd_1_54"

class CustomButton : public Button {
public:
    using Button::Button;
    void OnPressUpDel() {
        if (button_handle_ == nullptr) {
            return;
        }
        on_press_up_ = nullptr;
        iot_button_unregister_cb(button_handle_, BUTTON_PRESS_UP, nullptr);
    }
};

class CustomBoard : public WifiBoard {
private:
    CustomButton pwr_button_;
    Button volume_up_button_;
    Button volume_down_button_;
    i2c_master_bus_handle_t i2c_bus_ = nullptr;
    FaceDisplay* display_ = nullptr;
    PowerManager* power_manager_ = nullptr;
    PowerSaveTimer* power_save_timer_ = nullptr;
    Qmi8658 imu_;
    ShakeDetector shake_detector_;
    TaskHandle_t imu_task_ = nullptr;

    void InitializePowerManager() {
        power_manager_ = new PowerManager(BATTERY_CHARGING_PIN, BATTERY_ADC_PIN, BATTERY_EN_PIN);
        power_manager_->PowerON();
    }

    void InitializePowerSaveTimer() {
        // USB-powered SKU 33866 has no reliable battery rail. Keep dimming, skip auto shutdown.
        power_save_timer_ = new PowerSaveTimer(-1, 60, -1);
        power_save_timer_->OnEnterSleepMode([this]() {
            auto display = GetDisplay();
            display->SetChatMessage("system", "");
            display->SetEmotion("sleepy");
            GetBacklight()->SetBrightness(20);
        });
        power_save_timer_->OnExitSleepMode([this]() {
            auto display = GetDisplay();
            display->SetChatMessage("system", "");
            display->SetEmotion("neutral");
            GetBacklight()->RestoreBrightness();
        });
        power_save_timer_->SetEnabled(true);
    }

    void InitializeI2c() {
        i2c_master_bus_config_t i2c_bus_cfg = {
            .i2c_port = (i2c_port_t)0,
            .sda_io_num = AUDIO_CODEC_I2C_SDA_PIN,
            .scl_io_num = AUDIO_CODEC_I2C_SCL_PIN,
            .clk_source = I2C_CLK_SRC_DEFAULT,
            .glitch_ignore_cnt = 7,
            .intr_priority = 0,
            .trans_queue_depth = 0,
            .flags =
                {
                    .enable_internal_pullup = 1,
                },
        };
        ESP_ERROR_CHECK(i2c_new_master_bus(&i2c_bus_cfg, &i2c_bus_));
    }

    void InitializeSpi() {
        ESP_LOGI(TAG, "Initialize SPI bus");
        spi_bus_config_t buscfg = {};
        buscfg.mosi_io_num = DISPLAY_MOSI_PIN;
        buscfg.miso_io_num = DISPLAY_MISO_PIN;
        buscfg.sclk_io_num = DISPLAY_CLK_PIN;
        buscfg.quadwp_io_num = GPIO_NUM_NC;
        buscfg.quadhd_io_num = GPIO_NUM_NC;
        buscfg.max_transfer_sz = DISPLAY_WIDTH * DISPLAY_HEIGHT * sizeof(uint16_t);
        ESP_ERROR_CHECK(spi_bus_initialize(SPI3_HOST, &buscfg, SPI_DMA_CH_AUTO));
    }

    void InitializeLcdDisplay() {
        esp_lcd_panel_io_handle_t panel_io = nullptr;
        esp_lcd_panel_handle_t panel = nullptr;
        ESP_LOGI(TAG, "Install panel IO");
        esp_lcd_panel_io_spi_config_t io_config = {};
        io_config.cs_gpio_num = DISPLAY_CS_PIN;
        io_config.dc_gpio_num = DISPLAY_DC_PIN;
        io_config.spi_mode = DISPLAY_SPI_MODE;
        io_config.pclk_hz = 40 * 1000 * 1000;
        io_config.trans_queue_depth = 10;
        io_config.lcd_cmd_bits = 8;
        io_config.lcd_param_bits = 8;
        ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi(SPI3_HOST, &io_config, &panel_io));

        ESP_LOGI(TAG, "Install LCD driver");
        esp_lcd_panel_dev_config_t panel_config = {};
        panel_config.reset_gpio_num = DISPLAY_RST_PIN;
        panel_config.rgb_ele_order = DISPLAY_RGB_ORDER;
        panel_config.bits_per_pixel = 16;
        ESP_ERROR_CHECK(esp_lcd_new_panel_st7789(panel_io, &panel_config, &panel));

        esp_lcd_panel_reset(panel);
        esp_lcd_panel_init(panel);
        esp_lcd_panel_invert_color(panel, DISPLAY_INVERT_COLOR);
        esp_lcd_panel_swap_xy(panel, DISPLAY_SWAP_XY);
        esp_lcd_panel_mirror(panel, DISPLAY_MIRROR_X, DISPLAY_MIRROR_Y);

        display_ =
            new FaceDisplay(panel_io, panel, DISPLAY_WIDTH, DISPLAY_HEIGHT, DISPLAY_OFFSET_X,
                            DISPLAY_OFFSET_Y, DISPLAY_MIRROR_X, DISPLAY_MIRROR_Y, DISPLAY_SWAP_XY);
    }

    void InitializeButtons() {
        pwr_button_.OnPressUp([this]() {
            pwr_button_.OnClick([this]() {
                if (display_ != nullptr && display_->IsClockPage()) {
                    display_->ShowFacePage();
                }
                Application::GetInstance().ToggleChatState();
            });
            pwr_button_.OnLongPress([this]() {
                ESP_LOGI(TAG, "Power button long press");
                if (power_manager_ != nullptr) {
                    power_manager_->PowerOff();
                }
            });
            pwr_button_.OnDoubleClick([this]() {
                auto backlight = GetBacklight();
                if (backlight->brightness() == 0) {
                    backlight->SetBrightness(50, true);
                } else {
                    backlight->SetBrightness(0);
                }
            });
            pwr_button_.OnMultipleClick([this]() { EnterWifiConfigMode(); }, 3);
            pwr_button_.OnPressUpDel();
        });

        volume_up_button_.OnClick([this]() {
            auto codec = GetAudioCodec();
            auto volume = codec->output_volume() + 10;
            if (volume > 100) {
                volume = 100;
            }
            codec->SetOutputVolume(volume);
            GetDisplay()->ShowNotification(Lang::Strings::VOLUME + std::to_string(volume / 10));
        });
        volume_up_button_.OnLongPress([this]() {
            GetAudioCodec()->SetOutputVolume(100);
            GetDisplay()->ShowNotification(Lang::Strings::MAX_VOLUME);
        });
        volume_up_button_.OnDoubleClick([this]() {
            if (display_ != nullptr) {
                display_->TogglePage();
            }
        });

        volume_down_button_.OnClick([this]() {
            auto codec = GetAudioCodec();
            auto volume = codec->output_volume() - 10;
            if (volume < 0) {
                volume = 0;
            }
            codec->SetOutputVolume(volume);
            GetDisplay()->ShowNotification(Lang::Strings::VOLUME + std::to_string(volume / 10));
        });
        volume_down_button_.OnLongPress([this]() {
            GetAudioCodec()->SetOutputVolume(0);
            GetDisplay()->ShowNotification(Lang::Strings::MUTED);
        });

#if CONFIG_USE_DEVICE_AEC
        volume_down_button_.OnDoubleClick([this]() {
            auto& app = Application::GetInstance();
            if (app.GetDeviceState() == kDeviceStateIdle) {
                app.SetAecMode(app.GetAecMode() == kAecOff ? kAecOnDeviceSide : kAecOff);
            }
        });
#endif
    }

    void InitializeTools() {
        auto& mcp_server = McpServer::GetInstance();
        mcp_server.AddTool("self.system.reconfigure_wifi",
                           "Reboot the device and enter WiFi configuration mode.\n"
                           "**CAUTION** You must ask the user to confirm this action.",
                           PropertyList(), [this](const PropertyList& properties) {
                               EnterWifiConfigMode();
                               return true;
                           });
        mcp_server.AddUserOnlyTool("self.display.face", "Show the expression home page.",
                                   PropertyList(), [this](const PropertyList& properties) {
                                       if (display_ != nullptr) {
                                           display_->ShowFacePage();
                                       }
                                       return true;
                                   });
        mcp_server.AddUserOnlyTool("self.display.clock", "Show the clock page.", PropertyList(),
                                   [this](const PropertyList& properties) {
                                       if (display_ != nullptr) {
                                           display_->ShowClockPage();
                                       }
                                       return true;
                                   });
        mcp_server.AddUserOnlyTool("self.display.dizzy", "Show the local dizzy face for testing.",
                                   PropertyList(), [this](const PropertyList& properties) {
                                       if (display_ != nullptr) {
                                           display_->ShowDizzy();
                                       }
                                       return true;
                                   });
    }

    static void ImuTask(void* arg) {
        auto* board = static_cast<CustomBoard*>(arg);
        board->RunImuLoop();
    }

    void RunImuLoop() {
        ESP_LOGI(TAG, "IMU poll task started");
        while (true) {
            float ax = 0, ay = 0, az = 0;
            if (imu_.ReadAccelG(ax, ay, az)) {
                int64_t now_ms = esp_timer_get_time() / 1000;
                if (shake_detector_.Update(ax, ay, az, now_ms)) {
                    ESP_LOGI(TAG, "shake detected ax=%.2f ay=%.2f az=%.2f", ax, ay, az);
                    Application::GetInstance().Schedule([this]() {
                        if (display_ != nullptr) {
                            display_->ShowDizzy();
                        }
                    });
                }
            }
            vTaskDelay(pdMS_TO_TICKS(50));
        }
    }

    void InitializeImu() {
        if (!imu_.Begin(i2c_bus_)) {
            return;
        }
        xTaskCreate(ImuTask, "imu_shake", 3072, this, 3, &imu_task_);
    }

public:
    CustomBoard()
        : pwr_button_(PWR_BUTTON_GPIO),
          volume_up_button_(VOLUME_UP_BUTTON_GPIO),
          volume_down_button_(VOLUME_DOWN_BUTTON_GPIO) {
        InitializePowerManager();
        InitializePowerSaveTimer();
        InitializeI2c();
        InitializeSpi();
        InitializeLcdDisplay();
        InitializeButtons();
        InitializeTools();
        InitializeImu();
        GetBacklight()->RestoreBrightness();
        ESP_LOGI(TAG, "Board ready: esp32-s3-lcd-1.54");
    }

    virtual AudioCodec* GetAudioCodec() override {
        static BoxAudioCodec audio_codec(
            i2c_bus_, AUDIO_INPUT_SAMPLE_RATE, AUDIO_OUTPUT_SAMPLE_RATE, AUDIO_I2S_GPIO_MCLK,
            AUDIO_I2S_GPIO_BCLK, AUDIO_I2S_GPIO_WS, AUDIO_I2S_GPIO_DOUT, AUDIO_I2S_GPIO_DIN,
            AUDIO_CODEC_PA_PIN, AUDIO_CODEC_ES8311_ADDR, AUDIO_CODEC_ES7210_ADDR, true);
        return &audio_codec;
    }

    virtual Display* GetDisplay() override { return display_; }

    virtual Backlight* GetBacklight() override {
        static PwmBacklight backlight(DISPLAY_BACKLIGHT_PIN, DISPLAY_BACKLIGHT_OUTPUT_INVERT);
        return &backlight;
    }

    virtual bool GetBatteryLevel(int& level, bool& charging, bool& discharging) override {
        level = 0;
        charging = false;
        discharging = false;
        return false;
    }

    virtual void SetPowerSaveLevel(PowerSaveLevel level) override {
        if (level != PowerSaveLevel::LOW_POWER) {
            power_save_timer_->WakeUp();
        }
        WifiBoard::SetPowerSaveLevel(level);
    }
};

DECLARE_BOARD(CustomBoard);
