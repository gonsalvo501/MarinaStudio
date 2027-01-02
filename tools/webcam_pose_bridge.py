"""
Marina Studio — Offline Webcam Pose & Hand Scanner Bridge (v2.0.0)
Captures live upper-body / hand pose from webcam using MediaPipe + OpenCV
and streams bone angles (JSON) to %TEMP%/marina_webcam_pose.json at ~20 FPS.
"""
import json
import math
import os
import sys
import tempfile
import time

OUT_FILE = os.path.join(tempfile.gettempdir(), "marina_webcam_pose.json")

try:
    import cv2
    import mediapipe as mp
except ImportError:
    with open(OUT_FILE, "w", encoding="utf-8") as f:
        json.dump({"error": "Instala OpenCV y MediaPipe: pip install opencv-python mediapipe"}, f)
    sys.exit(0)


def angle_deg(a, b):
    return math.degrees(math.atan2(b[1] - a[1], b[0] - a[0]))


def clamp(v, lo, hi):
    return max(lo, min(hi, v))


def main():
    cap = cv2.VideoCapture(0)
    if not cap.isOpened():
        with open(OUT_FILE, "w", encoding="utf-8") as f:
            json.dump({"error": "No se detectó ninguna webcam activa."}, f)
        return

    mp_pose = mp.solutions.pose
    pose = mp_pose.Pose(min_detection_confidence=0.5, min_tracking_confidence=0.5)

    try:
        while True:
            ok, frame = cap.read()
            if not ok:
                break
            frame = cv2.flip(frame, 1)
            rgb = cv2.cvtColor(frame, cv2.COLOR_BGR2RGB)
            res = pose.process(rgb)

            payload = {"ts": time.time(), "ok": True}
            if res.pose_landmarks:
                lm = res.pose_landmarks.landmark
                def pt(idx): return (lm[idx].x, lm[idx].y, lm[idx].z)
                nose = pt(0)
                l_sh, r_sh = pt(11), pt(12)
                l_el, r_el = pt(13), pt(14)
                l_wr, r_wr = pt(15), pt(16)
                l_hip, r_hip = pt(23), pt(24)

                sh_mid = ((l_sh[0] + r_sh[0]) * 0.5, (l_sh[1] + r_sh[1]) * 0.5)
                hip_mid = ((l_hip[0] + r_hip[0]) * 0.5, (l_hip[1] + r_hip[1]) * 0.5)

                head_yaw = clamp((nose[0] - sh_mid[0]) * 260.0, -65.0, 65.0)
                head_pitch = clamp((nose[1] - (sh_mid[1] - 0.14)) * 220.0, -45.0, 45.0)
                spine_z = clamp((sh_mid[0] - hip_mid[0]) * 180.0, -35.0, 35.0)

                l_arm_z = clamp(angle_deg(l_sh, l_el) - 55.0, -110.0, 90.0)
                r_arm_z = clamp(125.0 - angle_deg(r_sh, r_el), -90.0, 110.0)
                l_el_bend = clamp(-(abs(angle_deg(l_el, l_wr) - angle_deg(l_sh, l_el))) * 0.85, -135.0, 0.0)
                r_el_bend = clamp(-(abs(angle_deg(r_el, r_wr) - angle_deg(r_sh, r_el))) * 0.85, -135.0, 0.0)

                payload.update({
                    "headYaw": head_yaw,
                    "headPitch": head_pitch,
                    "spineZ": spine_z,
                    "lArmZ": l_arm_z,
                    "rArmZ": r_arm_z,
                    "lElbowX": l_el_bend,
                    "rElbowX": r_el_bend
                })

            tmp = OUT_FILE + ".tmp"
            with open(tmp, "w", encoding="utf-8") as f:
                json.dump(payload, f)
            os.replace(tmp, OUT_FILE)

            cv2.imshow("Marina Studio - Webcam Pose (Pulsa Q para cerrar)", frame)
            if cv2.waitKey(30) & 0xFF == ord("q"):
                break
    finally:
        cap.release()
        cv2.destroyAllWindows()


if __name__ == "__main__":
    main()
