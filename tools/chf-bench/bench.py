"""用双轴台架记录核算平均速度和折算到减速箱输出端的转矩余量。"""

import argparse
import json
import math
from pathlib import Path


AXES = {"yaw": "右偏航", "pitch": "左俯仰"}
TEXT_FIELDS = ("sku", "load", "conditions")
NUMBER_FIELDS = (
    "travel_deg",
    "duration_s",
    "external_ratio",
    "motor_step_deg",
    "gear_ratio",
    "external_efficiency",
    "joint_breakaway_nm",
    "joint_breakaway_force_n",
    "joint_lever_arm_mm",
    "gearbox_running_available_nm",
)


def check_object(value, fields, label):
    if not isinstance(value, dict):
        raise ValueError(f"{label} 必须是 JSON 对象")
    unknown = value.keys() - set(fields)
    if unknown:
        raise ValueError(f"{label} 有未知字段：{', '.join(sorted(unknown))}")


def read_axis(record, label):
    check_object(record, TEXT_FIELDS + NUMBER_FIELDS, label)
    values = {}
    for key in TEXT_FIELDS:
        value = record.get(key)
        if value is not None and not isinstance(value, str):
            raise ValueError(f"{label}.{key} 必须是文字或 null")
        values[key] = (value.strip() or None) if value is not None else None

    for key in NUMBER_FIELDS:
        value = record.get(key)
        if value is not None:
            if type(value) not in (int, float) or not math.isfinite(value):
                raise ValueError(f"{label}.{key} 必须是有限数字或 null")
            if key in ("joint_breakaway_nm", "joint_breakaway_force_n",
                       "gearbox_running_available_nm"):
                if value < 0:
                    raise ValueError(f"{label}.{key} 必须大于等于 0")
            elif value <= 0:
                raise ValueError(f"{label}.{key} 必须大于 0")
            if key == "external_efficiency" and value > 1:
                raise ValueError(f"{label}.{key} 必须小于等于 1")
        values[key] = value
    return values


def calculate(values, label):
    travel, seconds, external, step, gear, efficiency, torque, force, arm, available = (
        values[key] for key in NUMBER_FIELDS
    )
    if torque is not None and (force is not None or arm is not None):
        raise ValueError(f"{label} 启动阻力请二选一填写：转矩，或拉力与力臂")
    if torque is None and force is not None and arm is not None:
        torque = force * (arm / 1000)

    joint_rpm = gearbox_rpm = full_steps_hz = required_nm = margin_nm = None
    if travel is not None and seconds is not None:
        joint_rpm = travel / seconds / 6
        if external is not None:
            gearbox_rpm = joint_rpm * external
            if step is not None and gear is not None:
                full_steps_hz = gearbox_rpm / 60 * gear * (360 / step)
    if torque is not None and external is not None and efficiency is not None:
        required_nm = torque / external / efficiency
        if available is not None:
            margin_nm = available - required_nm

    comparison = "待测"
    if margin_nm is not None:
        comparison = "有正余量" if margin_nm > 0 else "无正余量"
    return {
        "joint_mean_rpm": joint_rpm,
        "gearbox_output_mean_rpm": gearbox_rpm,
        "motor_full_steps_per_s": full_steps_hz,
        "joint_breakaway_nm": torque,
        "gearbox_required_breakaway_nm": required_nm,
        "gearbox_margin_nm": margin_nm,
        "torque_comparison": comparison,
    }


def display(values):
    return {key: "待测" if value is None else value for key, value in values.items()}


def report(record):
    check_object(record, ("example", *AXES), "记录")
    if type(record.get("example")) is not bool:
        raise ValueError("example 必须填写 true（演示）或 false（台架记录）")
    result = {
        "用途": "演示，不作为验收" if record["example"] else "台架记录，仅作工况核算",
    }
    for axis, label in AXES.items():
        values = read_axis(record.get(axis, {}), axis)
        result[label] = {
            "输入": display(values),
            "核算": display(calculate(values, axis)),
        }
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("record", type=Path, help="双轴 JSON 记录（UTF-8）")
    args = parser.parse_args()
    try:
        record = json.loads(args.record.read_text(encoding="utf-8-sig"))
        output = json.dumps(report(record), ensure_ascii=False, allow_nan=False, indent=2)
    except (OSError, ValueError, OverflowError, ZeroDivisionError) as error:
        parser.error(str(error))
    print(output)


if __name__ == "__main__":
    main()
