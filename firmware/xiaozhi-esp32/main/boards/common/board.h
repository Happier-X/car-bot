#ifndef BOARD_H
#define BOARD_H

#include <http.h>
#include <web_socket.h>
#include <mqtt.h>
#include <udp.h>
#include <string>
#include <functional>
#include <network_interface.h>

#include "led/led.h"
#include "backlight.h"
#include "camera.h"
#include "assets.h"

/**
 * Network events for unified callback
 */
enum class NetworkEvent {
    Scanning,              // Network is scanning (WiFi scanning, etc.)
    Connecting,            // Network is connecting (data: SSID/network name)
    Connected,             // Network connected successfully (data: SSID/network name)
    Disconnected,          // Network disconnected
    WifiConfigModeEnter,   // Entered WiFi configuration mode
    WifiConfigModeExit,    // Exited WiFi configuration mode
    // Cellular modem specific events
    ModemDetecting,        // Detecting modem (baud rate, module type)
    ModemErrorNoSim,       // No SIM card detected
    ModemErrorRegDenied,   // Network registration denied
    ModemErrorInitFailed,  // Modem initialization failed
    ModemErrorTimeout      // Operation timeout
};

// Power save level enumeration
enum class PowerSaveLevel {
    LOW_POWER,    // Maximum power saving (lowest power consumption)
    BALANCED,     // Medium power saving (balanced)
    PERFORMANCE,  // No power saving (maximum power consumption / full performance)
};

// Network event callback type (event, data)
// data contains additional info like SSID for Connecting/Connected events
using NetworkEventCallback = std::function<void(NetworkEvent event, const std::string& data)>;

void* create_board();
class AudioCodec;
class AlarmManager;
class WeatherService;
class Display;
class Board {
private:
    Board(const Board&) = delete; // 禁用拷贝构造函数
    Board& operator=(const Board&) = delete; // 禁用赋值操作

protected:
    Board();
    std::string GenerateUuid();

    // 软件生成的设备唯一标识
    std::string uuid_;

public:
    static Board& GetInstance() {
        static Board* instance = static_cast<Board*>(create_board());
        return *instance;
    }

    virtual ~Board() = default;
    virtual std::string GetBoardType() = 0;
    virtual std::string GetUuid() { return uuid_; }
    virtual Backlight* GetBacklight() { return nullptr; }
    virtual Led* GetLed();
    virtual AudioCodec* GetAudioCodec() = 0;
    virtual bool GetTemperature(float& esp32temp);
    virtual Display* GetDisplay();
    virtual std::string GetSensorSummary() { return ""; }
    virtual bool GetClimate(float& temperature, float& humidity) {
        (void)temperature;
        (void)humidity;
        return false;
    }
    virtual void OnClockTick() {}
    virtual bool IsAlarmRinging() { return false; }
    // 最近一次六轴读数：加速度 g、角速度 度/秒；返回 false 表示还没有数据
    virtual bool GetMotion(float accel[3], float gyro[3]) { (void)accel; (void)gyro; return false; }
    // 舵机需显式启用；脉宽范围由板级配置限制，尚未标定为机械角度。
    virtual void EnableHeadServos(bool enable) { (void)enable; }
    virtual void SetHeadServoPulse(int yaw_us, int pitch_us) { (void)yaw_us; (void)pitch_us; }
    // 以角度为目标，由板级限速逼近；调用方只设目标，不直接写脉宽。
    virtual void SetHeadPanTarget(int pan_deg) { (void)pan_deg; }
    virtual void SetHeadPitchTarget(int pitch_deg) { (void)pitch_deg; }
    // 读回当前已逼近到的角度（限速过程中的实时值），没有舵机的板子恒为 0。
    virtual int GetHeadPanAngle() { return 0; }
    virtual int GetHeadPitchAngle() { return 0; }
    // 运行时开关：音乐律动（默认关闭，正式固件零行为变化）。
    virtual void SetGrooveEnabled(bool enable) { (void)enable; }
    // 闹钟管理器（只有带闹钟的板子返回非空）。
    virtual AlarmManager* GetAlarmManager() { return nullptr; }
    virtual WeatherService* GetWeather() { return nullptr; }
    virtual bool IsGrooveEnabled() { return false; }
    virtual Camera* GetCamera();
    virtual NetworkInterface* GetNetwork() = 0;
    virtual void StartNetwork() = 0;
    virtual void SetNetworkEventCallback(NetworkEventCallback callback) { (void)callback; }
    virtual const char* GetNetworkStateIcon() = 0;
    virtual bool GetBatteryLevel(int &level, bool& charging, bool& discharging);
    virtual std::string GetSystemInfoJson();
    virtual void SetPowerSaveLevel(PowerSaveLevel level) = 0;
    virtual std::string GetBoardJson() = 0;
    virtual std::string GetDeviceStatusJson() = 0;
};

#define DECLARE_BOARD(BOARD_CLASS_NAME) \
void* create_board() { \
    return new BOARD_CLASS_NAME(); \
}

#endif // BOARD_H
