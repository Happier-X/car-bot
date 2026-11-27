#pragma once

#include <ctime>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

class AlarmManager {
public:
    void Load();
    void OnClockTick();

    std::string Set(int hour, int minute, const std::string& repeat, const std::string& label);
    std::string List();
    std::string Cancel(int id, const std::string& time);
    std::string Stop();

    static bool ParseTime(const std::string& input, int& hour, int& minute);

    bool StopRinging();
    bool IsRinging() const;

private:
    struct Alarm {
        int id = 0;
        int hour = 0;
        int minute = 0;
        std::string repeat;
        std::string label;
        int64_t next_fire = 0;
    };

    void SaveLocked();
    void RecomputeAllLocked(time_t now, const struct tm& tm_now);
    bool MarkFiredLocked(int id, time_t now);
    void StartRingingLocked(int id, const std::string& time_text, const std::string& label, int64_t now_ms);
    bool StopRingingLocked();
    int NextFreeIdLocked() const;
    std::string MakeNotificationLocked() const;
    static bool ReadLocalTime(time_t& now, struct tm& tm_now);
    static int64_t ComputeNextFire(int hour, int minute, time_t now, const struct tm& tm_now);

    mutable std::mutex mutex_;
    std::vector<Alarm> alarms_;
    bool time_synced_seen_ = false;

    bool ringing_ = false;
    int ringing_id_ = 0;
    int64_t ringing_started_ms_ = 0;
    int64_t next_beep_ms_ = 0;
    std::string ringing_time_;
    std::string ringing_label_;

    bool pending_ = false;
    int pending_id_ = 0;
    int64_t pending_due_epoch_ = 0;
    int64_t pending_since_ms_ = 0;
    std::string pending_time_;
    std::string pending_label_;
    int pending_coalesced_ = 0;
};
