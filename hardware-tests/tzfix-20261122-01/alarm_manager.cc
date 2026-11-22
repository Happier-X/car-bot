#include "alarm_manager.h"

#include "application.h"
#include "assets/lang_config.h"
#include "board.h"
#include "cjson_utils.h"
#include "display.h"
#include "settings.h"

#include <esp_log.h>
#include <esp_timer.h>

#include <algorithm>
#include <cctype>
#include <cstdio>

#define TAG "Alarm"

namespace {

constexpr int kMaxAlarms = 5;
constexpr int64_t kRingDurationMs = 60000;
constexpr int64_t kBeepIntervalMs = 2500;
constexpr int64_t kPendingLimitMs = 180000;
constexpr int64_t kDueGraceSeconds = 60;
constexpr size_t kMaxLabelBytes = 32;

std::string PrintJson(cJSON* root) {
    CJsonStringUniquePtr text(cJSON_PrintUnformatted(root));
    return text != nullptr ? std::string(text.get()) : std::string("{}");
}

std::string ErrorJson(const char* code) {
    CJsonUniquePtr root(cJSON_CreateObject());
    if (root == nullptr) {
        return {};
    }
    cJSON_AddBoolToObject(root.get(), "ok", false);
    cJSON_AddStringToObject(root.get(), "error", code);
    return PrintJson(root.get());
}

std::string TimeText(int hour, int minute) {
    char text[8];
    std::snprintf(text, sizeof(text), "%02d:%02d", hour, minute);
    return text;
}

std::string Trim(const std::string& value) {
    size_t begin = 0;
    size_t end = value.size();
    while (begin < end && std::isspace(static_cast<unsigned char>(value[begin]))) {
        ++begin;
    }
    while (end > begin && std::isspace(static_cast<unsigned char>(value[end - 1]))) {
        --end;
    }
    return value.substr(begin, end - begin);
}

void ShowRingNotification(const std::string& text) {
    auto* display = Board::GetInstance().GetDisplay();
    if (display != nullptr) {
        display->ShowNotification(text, static_cast<int>(kRingDurationMs));
    }
}

void RestoreStatusAfterRing() {
    Application::GetInstance().Schedule([]() {
        auto* display = Board::GetInstance().GetDisplay();
        if (display == nullptr) {
            return;
        }
        display->ShowNotification("", 1);
        display->UpdateStatusBar(true);
    });
}

}  // namespace

void AlarmManager::Load() {
    std::lock_guard<std::mutex> lock(mutex_);
    alarms_.clear();

    Settings settings("alarm");
    const std::string state = settings.GetString("state");
    if (state.empty()) {
        return;
    }

    CJsonUniquePtr root(cJSON_Parse(state.c_str()));
    if (root == nullptr || !cJSON_IsObject(root.get())) {
        ESP_LOGW(TAG, "alarm state parse failed, keeping empty list");
        return;
    }
    const cJSON* version = cJSON_GetObjectItem(root.get(), "version");
    if (!cJSON_IsNumber(version) || version->valueint != 1) {
        ESP_LOGW(TAG, "unsupported alarm state version");
        return;
    }
    const cJSON* list = cJSON_GetObjectItem(root.get(), "alarms");
    if (!cJSON_IsArray(list)) {
        ESP_LOGW(TAG, "alarm state has no alarms array");
        return;
    }

    const int count = cJSON_GetArraySize(list);
    for (int i = 0; i < count && alarms_.size() < kMaxAlarms; ++i) {
        const cJSON* item = cJSON_GetArrayItem(list, i);
        if (!cJSON_IsObject(item)) {
            continue;
        }
        const cJSON* hour = cJSON_GetObjectItem(item, "hour");
        const cJSON* minute = cJSON_GetObjectItem(item, "minute");
        if (!cJSON_IsNumber(hour) || !cJSON_IsNumber(minute)) {
            continue;
        }
        if (hour->valueint < 0 || hour->valueint > 23 || minute->valueint < 0 ||
            minute->valueint > 59) {
            continue;
        }

        Alarm alarm;
        alarm.hour = hour->valueint;
        alarm.minute = minute->valueint;
        const cJSON* repeat = cJSON_GetObjectItem(item, "repeat");
        alarm.repeat = cJSON_IsString(repeat) ? repeat->valuestring : "once";
        if (alarm.repeat != "daily") {
            alarm.repeat = "once";
        }
        const cJSON* label = cJSON_GetObjectItem(item, "label");
        if (cJSON_IsString(label)) {
            alarm.label = label->valuestring;
            if (alarm.label.size() > kMaxLabelBytes) {
                alarm.label.resize(kMaxLabelBytes);
            }
        }
        const cJSON* id = cJSON_GetObjectItem(item, "id");
        alarm.id = cJSON_IsNumber(id) ? id->valueint : 0;
        const cJSON* next_fire = cJSON_GetObjectItem(item, "next_fire");
        alarm.next_fire = cJSON_IsNumber(next_fire) ? static_cast<int64_t>(next_fire->valuedouble) : 0;
        alarms_.push_back(std::move(alarm));
    }

    std::vector<bool> used(kMaxAlarms + 1, false);
    for (auto& alarm : alarms_) {
        if (alarm.id < 1 || alarm.id > kMaxAlarms || used[alarm.id]) {
            alarm.id = 0;
        } else {
            used[alarm.id] = true;
        }
    }
    for (auto& alarm : alarms_) {
        if (alarm.id == 0) {
            alarm.id = NextFreeIdLocked();
        }
    }
    std::sort(alarms_.begin(), alarms_.end(),
              [](const Alarm& left, const Alarm& right) { return left.id < right.id; });

    ESP_LOGI(TAG, "loaded %u alarm(s)", static_cast<unsigned>(alarms_.size()));
}

void AlarmManager::OnClockTick() {
    const int64_t now_ms = esp_timer_get_time() / 1000;
    time_t now = 0;
    struct tm tm_now = {};

    if (!ReadLocalTime(now, tm_now)) {
        bool restore = false;
        int stopped_id = 0;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (ringing_ && now_ms - ringing_started_ms_ >= kRingDurationMs) {
                stopped_id = ringing_id_;
                restore = StopRingingLocked();
            }
            if (pending_ && now_ms - pending_since_ms_ > kPendingLimitMs) {
                ESP_LOGW(TAG, "late_dropped id=%d due=%s due_epoch=%lld waited_ms=%lld",
                         pending_id_, pending_time_.c_str(),
                         static_cast<long long>(pending_due_epoch_),
                         static_cast<long long>(now_ms - pending_since_ms_));
                pending_ = false;
                pending_due_epoch_ = 0;
                pending_coalesced_ = 0;
            }
        }
        if (restore) {
            ESP_LOGI(TAG, "ring timeout id=%d", stopped_id);
            RestoreStatusAfterRing();
        }
        return;
    }

    bool beep = false;
    bool show_ring = false;
    bool restore = false;
    std::string notification;
    int stopped_id = 0;

    {
        std::lock_guard<std::mutex> lock(mutex_);

        if (!time_synced_seen_) {
            time_synced_seen_ = true;
            RecomputeAllLocked(now, tm_now);
        }

        const bool idle =
            Application::GetInstance().GetDeviceState() == kDeviceStateIdle;

        if (ringing_) {
            if (now_ms - ringing_started_ms_ >= kRingDurationMs) {
                stopped_id = ringing_id_;
                restore = StopRingingLocked();
            } else if (idle && now_ms >= next_beep_ms_) {
                next_beep_ms_ = now_ms + kBeepIntervalMs;
                beep = true;
            }
        }

        if (!restore && !ringing_ && pending_) {
            if (now_ms - pending_since_ms_ > kPendingLimitMs) {
                ESP_LOGW(TAG, "late_dropped id=%d due=%s due_epoch=%lld waited_ms=%lld",
                         pending_id_, pending_time_.c_str(),
                         static_cast<long long>(pending_due_epoch_),
                         static_cast<long long>(now_ms - pending_since_ms_));
                pending_ = false;
                pending_due_epoch_ = 0;
                pending_coalesced_ = 0;
            } else if (idle) {
                StartRingingLocked(pending_id_, pending_time_, pending_label_, now_ms);
                pending_ = false;
                notification = MakeNotificationLocked();
                show_ring = true;
                beep = true;
                ESP_LOGI(TAG, "late ring id=%d due=%s late_ms=%lld coalesced=%d", ringing_id_,
                         ringing_time_.c_str(),
                         static_cast<long long>(now_ms - pending_since_ms_), pending_coalesced_);
                pending_due_epoch_ = 0;
                pending_coalesced_ = 0;
            }
        }

        if (!restore) {
            struct Due {
                int id;
                int hour;
                int minute;
                std::string label;
                int64_t next_fire;
            };
            std::vector<Due> due;
            bool missed_changed = false;

            size_t index = 0;
            while (index < alarms_.size()) {
                const Alarm& alarm = alarms_[index];
                const int id = alarm.id;
                const int64_t next_fire = alarm.next_fire;
                if (next_fire > 0 && now >= next_fire) {
                    if (now - next_fire > kDueGraceSeconds) {
                        ESP_LOGW(TAG, "missed id=%d due=%lld", id,
                                 static_cast<long long>(next_fire));
                        if (MarkFiredLocked(id, now)) {
                            missed_changed = true;
                        }
                        continue;
                    }
                    due.push_back(Due{id, alarm.hour, alarm.minute, alarm.label, next_fire});
                }
                ++index;
            }

            if (!due.empty()) {
                std::sort(due.begin(), due.end(),
                          [](const Due& left, const Due& right) {
                              return left.next_fire < right.next_fire;
                          });
                const Due& first = due.front();
                if (!ringing_ && !pending_) {
                    if (idle) {
                        StartRingingLocked(first.id, TimeText(first.hour, first.minute),
                                           first.label, now_ms);
                        notification = MakeNotificationLocked();
                        show_ring = true;
                        beep = true;
                        ESP_LOGI(TAG, "fire id=%d at %s", ringing_id_, ringing_time_.c_str());
                    } else {
                        pending_ = true;
                        pending_id_ = first.id;
                        pending_due_epoch_ = first.next_fire;
                        pending_since_ms_ = now_ms;
                        pending_time_ = TimeText(first.hour, first.minute);
                        pending_label_ = first.label;
                        pending_coalesced_ = static_cast<int>(due.size()) - 1;
                        ESP_LOGW(TAG,
                                 "pending id=%d due=%s due_epoch=%lld limit_ms=%lld coalesced=%d",
                                 pending_id_, pending_time_.c_str(),
                                 static_cast<long long>(pending_due_epoch_),
                                 static_cast<long long>(kPendingLimitMs), pending_coalesced_);
                    }
                } else if (pending_) {
                    pending_coalesced_ += static_cast<int>(due.size());
                    ESP_LOGI(TAG, "coalesced %u alarm(s) into pending", static_cast<unsigned>(due.size()));
                } else {
                    ESP_LOGI(TAG, "coalesced %u alarm(s) into ring", static_cast<unsigned>(due.size()));
                }

                for (const auto& item : due) {
                    MarkFiredLocked(item.id, now);
                }
                SaveLocked();
            } else if (missed_changed) {
                SaveLocked();
            }
        }
    }

    if (show_ring) {
        ShowRingNotification(notification);
    }
    if (beep) {
        Application::GetInstance().PlaySound(Lang::Sounds::OGG_EXCLAMATION);
    }
    if (restore) {
        ESP_LOGI(TAG, "ring timeout id=%d", stopped_id);
        RestoreStatusAfterRing();
    }
}

bool AlarmManager::ParseTime(const std::string& input, int& hour, int& minute) {
    const std::string text = Trim(input);
    char extra = 0;
    int parsed_hour = -1;
    int parsed_minute = -1;
    if (std::sscanf(text.c_str(), "%d:%d%c", &parsed_hour, &parsed_minute, &extra) != 2) {
        return false;
    }
    if (parsed_hour < 0 || parsed_hour > 23 || parsed_minute < 0 || parsed_minute > 59) {
        return false;
    }
    hour = parsed_hour;
    minute = parsed_minute;
    return true;
}

std::string AlarmManager::Set(int hour, int minute, const std::string& repeat,
                              const std::string& label) {
    if (hour < 0 || hour > 23 || minute < 0 || minute > 59) {
        return ErrorJson("invalid_time");
    }
    if (repeat != "once" && repeat != "daily") {
        return ErrorJson("invalid_repeat");
    }
    if (label.size() > kMaxLabelBytes) {
        return ErrorJson("label_too_long");
    }

    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& alarm : alarms_) {
        if (alarm.hour == hour && alarm.minute == minute && alarm.repeat == repeat) {
            CJsonUniquePtr root(cJSON_CreateObject());
            if (root == nullptr) {
                return {};
            }
            cJSON_AddBoolToObject(root.get(), "ok", false);
            cJSON_AddStringToObject(root.get(), "error", "duplicate_alarm");
            cJSON_AddNumberToObject(root.get(), "id", alarm.id);
            return PrintJson(root.get());
        }
    }
    if (alarms_.size() >= kMaxAlarms) {
        return ErrorJson("alarm_limit_reached");
    }

    Alarm alarm;
    alarm.id = NextFreeIdLocked();
    if (alarm.id == 0) {
        return ErrorJson("alarm_limit_reached");
    }
    alarm.hour = hour;
    alarm.minute = minute;
    alarm.repeat = repeat;
    alarm.label = label;

    time_t now = 0;
    struct tm tm_now = {};
    const bool synced = ReadLocalTime(now, tm_now);
    alarm.next_fire = synced ? ComputeNextFire(hour, minute, now, tm_now) : 0;
    alarms_.push_back(alarm);
    SaveLocked();

    ESP_LOGI(TAG, "set id=%d %02d:%02d repeat=%s synced=%d next_fire=%lld", alarm.id, hour,
             minute, repeat.c_str(), synced ? 1 : 0,
             static_cast<long long>(alarm.next_fire));

    CJsonUniquePtr root(cJSON_CreateObject());
    if (root == nullptr) {
        return {};
    }
    cJSON_AddBoolToObject(root.get(), "ok", true);
    cJSON_AddNumberToObject(root.get(), "id", alarm.id);
    cJSON_AddStringToObject(root.get(), "time", TimeText(hour, minute).c_str());
    cJSON_AddStringToObject(root.get(), "repeat", repeat.c_str());
    if (!label.empty()) {
        cJSON_AddStringToObject(root.get(), "label", label.c_str());
    }
    cJSON_AddBoolToObject(root.get(), "time_synced", synced);
    if (synced) {
        cJSON_AddNumberToObject(root.get(), "next_fire", static_cast<double>(alarm.next_fire));
    } else {
        cJSON_AddNullToObject(root.get(), "next_fire");
    }
    return PrintJson(root.get());
}

std::string AlarmManager::List() {
    std::lock_guard<std::mutex> lock(mutex_);

    time_t now = 0;
    struct tm tm_now = {};
    const bool synced = ReadLocalTime(now, tm_now);

    CJsonUniquePtr root(cJSON_CreateObject());
    if (root == nullptr) {
        return {};
    }
    cJSON_AddBoolToObject(root.get(), "time_synced", synced);
    cJSON_AddNumberToObject(root.get(), "count", static_cast<int>(alarms_.size()));
    cJSON* list = cJSON_AddArrayToObject(root.get(), "alarms");
    if (list == nullptr) {
        return {};
    }
    for (const auto& alarm : alarms_) {
        cJSON* item = cJSON_CreateObject();
        if (item == nullptr) {
            continue;
        }
        cJSON_AddNumberToObject(item, "id", alarm.id);
        cJSON_AddStringToObject(item, "time", TimeText(alarm.hour, alarm.minute).c_str());
        cJSON_AddStringToObject(item, "repeat", alarm.repeat.c_str());
        cJSON_AddStringToObject(item, "label", alarm.label.c_str());
        if (synced && alarm.next_fire > 0) {
            cJSON_AddNumberToObject(item, "next_fire", static_cast<double>(alarm.next_fire));
        } else {
            cJSON_AddNullToObject(item, "next_fire");
        }
        cJSON_AddItemToArray(list, item);
    }
    return PrintJson(root.get());
}

std::string AlarmManager::Cancel(int id, const std::string& time) {
    if (id <= 0 && Trim(time).empty()) {
        return ErrorJson("missing_argument");
    }
    int hour = 0;
    int minute = 0;
    if (id <= 0 && !ParseTime(time, hour, minute)) {
        return ErrorJson("invalid_time");
    }

    bool stopped = false;
    int removed = 0;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto it = alarms_.begin(); it != alarms_.end();) {
            const bool match = id > 0 ? it->id == id : (it->hour == hour && it->minute == minute);
            if (!match) {
                ++it;
                continue;
            }
            if (ringing_ && ringing_id_ == it->id) {
                stopped = StopRingingLocked();
            }
            it = alarms_.erase(it);
            ++removed;
        }
        if (removed > 0) {
            SaveLocked();
        }
    }

    if (stopped) {
        RestoreStatusAfterRing();
    }
    if (removed == 0) {
        return ErrorJson("alarm_not_found");
    }

    CJsonUniquePtr root(cJSON_CreateObject());
    if (root == nullptr) {
        return {};
    }
    cJSON_AddBoolToObject(root.get(), "ok", true);
    cJSON_AddNumberToObject(root.get(), "removed", removed);
    cJSON_AddBoolToObject(root.get(), "ring_stopped", stopped);
    return PrintJson(root.get());
}

std::string AlarmManager::Stop() {
    const bool stopped = StopRinging();
    CJsonUniquePtr root(cJSON_CreateObject());
    if (root == nullptr) {
        return {};
    }
    cJSON_AddBoolToObject(root.get(), "ok", true);
    cJSON_AddBoolToObject(root.get(), "stopped", stopped);
    return PrintJson(root.get());
}

bool AlarmManager::StopRinging() {
    bool stopped = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stopped = StopRingingLocked();
    }
    if (stopped) {
        RestoreStatusAfterRing();
    }
    return stopped;
}

bool AlarmManager::IsRinging() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return ringing_;
}

void AlarmManager::SaveLocked() {
    CJsonUniquePtr root(cJSON_CreateObject());
    if (root == nullptr) {
        return;
    }
    cJSON_AddNumberToObject(root.get(), "version", 1);
    cJSON* list = cJSON_AddArrayToObject(root.get(), "alarms");
    if (list == nullptr) {
        return;
    }
    for (const auto& alarm : alarms_) {
        cJSON* item = cJSON_CreateObject();
        if (item == nullptr) {
            continue;
        }
        cJSON_AddNumberToObject(item, "id", alarm.id);
        cJSON_AddNumberToObject(item, "hour", alarm.hour);
        cJSON_AddNumberToObject(item, "minute", alarm.minute);
        cJSON_AddStringToObject(item, "repeat", alarm.repeat.c_str());
        cJSON_AddStringToObject(item, "label", alarm.label.c_str());
        cJSON_AddNumberToObject(item, "next_fire", static_cast<double>(alarm.next_fire));
        cJSON_AddItemToArray(list, item);
    }
    const std::string state = PrintJson(root.get());
    if (state.empty() || state == "{}") {
        ESP_LOGE(TAG, "alarm state serialization failed");
        return;
    }
    Settings settings("alarm", true);
    settings.SetString("state", state);
}

void AlarmManager::RecomputeAllLocked(time_t now, const struct tm& tm_now) {
    if (alarms_.empty()) {
        return;
    }
    for (auto& alarm : alarms_) {
        alarm.next_fire = ComputeNextFire(alarm.hour, alarm.minute, now, tm_now);
    }
    SaveLocked();
    ESP_LOGI(TAG, "time synced, recomputed %u alarm(s)", static_cast<unsigned>(alarms_.size()));
}

bool AlarmManager::MarkFiredLocked(int id, time_t now) {
    for (auto it = alarms_.begin(); it != alarms_.end(); ++it) {
        if (it->id != id) {
            continue;
        }
        if (it->repeat == "daily") {
            int64_t next = it->next_fire > 0 ? it->next_fire : static_cast<int64_t>(now);
            do {
                next += 86400;
            } while (next <= static_cast<int64_t>(now));
            it->next_fire = next;
        } else {
            alarms_.erase(it);
        }
        return true;
    }
    return false;
}

void AlarmManager::StartRingingLocked(int id, const std::string& time_text,
                                      const std::string& label, int64_t now_ms) {
    ringing_ = true;
    ringing_id_ = id;
    ringing_time_ = time_text;
    ringing_label_ = label;
    ringing_started_ms_ = now_ms;
    next_beep_ms_ = now_ms + kBeepIntervalMs;
}

bool AlarmManager::StopRingingLocked() {
    if (!ringing_) {
        return false;
    }
    ringing_ = false;
    ringing_id_ = 0;
    ringing_time_.clear();
    ringing_label_.clear();
    ringing_started_ms_ = 0;
    next_beep_ms_ = 0;
    return true;
}

int AlarmManager::NextFreeIdLocked() const {
    for (int id = 1; id <= kMaxAlarms; ++id) {
        bool used = false;
        for (const auto& alarm : alarms_) {
            if (alarm.id == id) {
                used = true;
                break;
            }
        }
        if (!used) {
            return id;
        }
    }
    return 0;
}

std::string AlarmManager::MakeNotificationLocked() const {
    std::string text = "闹钟 " + ringing_time_;
    if (!ringing_label_.empty()) {
        text += " ";
        text += ringing_label_;
    }
    return text;
}

bool AlarmManager::ReadLocalTime(time_t& now, struct tm& tm_now) {
    now = time(nullptr);
    if (now <= 0) {
        return false;
    }
    localtime_r(&now, &tm_now);
    const int year = tm_now.tm_year + 1900;
    return year >= 2025 && year <= 2100;
}

int64_t AlarmManager::ComputeNextFire(int hour, int minute, time_t now,
                                      const struct tm& tm_now) {
    struct tm target = tm_now;
    target.tm_hour = hour;
    target.tm_min = minute;
    target.tm_sec = 0;
    target.tm_isdst = -1;
    time_t fire = mktime(&target);
    if (fire < 0) {
        return 0;
    }
    if (fire <= now) {
        fire += 86400;
    }
    return static_cast<int64_t>(fire);
}
