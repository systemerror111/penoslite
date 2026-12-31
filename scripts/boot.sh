#!/bin/sh
# Xiangsu PenOS · 开机启动脚本（M0：稳定性增强 + 校时/RTC + 日志轮转 + USB 诊断）
# 原系统 guliteos_test 被 /data/pre_run.sh 阻止启动，本脚本接管：
#   1. 检查开机 gadget（S65 已被 pre_run 覆盖为 mtp+adb）；健康则跳过重建，异常才重建
#   2. 启动 WiFi + DHCP
#   3. 背光拉满
#   4. 启动 Xiangsu PenOS（面板负责喂硬件看门狗）
#   5. 联网校时 + 写回 RTC（每 60 秒复校，RTC 实测漂移约 -5.5s/分钟）
#   6. 常驻守护：面板 / adbd / wpa_supplicant 掉线自动拉起，USB 状态落日志
P=/sys_data/panel
LOG=$P/boot.log
G=/sys/kernel/config/usb_gadget/g1
UDC=lb_hdc.0
HOST=virgo-44e64a004dd2
exec >>$LOG 2>&1
echo "==== panel boot $(date) ===="

log_rotate() {
  [ -f "$LOG" ] || return 0
  sz=$(wc -c < "$LOG" 2>/dev/null || echo 0)
  if [ "$sz" -gt 262144 ]; then
    cp "$LOG" "$LOG.1" 2>/dev/null
    : > "$LOG"
    echo "[log] 轮转 boot.log ($sz bytes)"
  fi
}

cleanup_gadget() {
  [ -d $G ] || return 0
  echo "" > $G/UDC 2>/dev/null
  rm -f $G/configs/c.1/ffs.adb $G/configs/c.1/ffs.mtp 2>/dev/null
  rmdir $G/functions/ffs.adb $G/functions/ffs.mtp 2>/dev/null
  rmdir $G/configs/c.1/strings/0x409 $G/configs/c.1 2>/dev/null
  rmdir $G/strings/0x409 2>/dev/null
  rmdir $G 2>/dev/null
  umount /dev/usb-ffs/adb 2>/dev/null
  umount /dev/ffs-mtp 2>/dev/null
  killall adbd 2>/dev/null
  killall umtprd 2>/dev/null
  rmdir /dev/usb-ffs/adb 2>/dev/null
  rmdir /dev/ffs-mtp 2>/dev/null
}

usb_state() {
  st=$(cat /sys/class/udc/$UDC/state 2>/dev/null)
  sc=$(cat /sys/class/udc/$UDC/soft_connect 2>/dev/null)
  udc=$(cat $G/UDC 2>/dev/null)
  echo "state=$st soft_connect=$sc UDC=$udc adbd=$(pidof adbd) gadget=$(ls $G/functions 2>/dev/null | tr '\n' ',')"
}

rebuild_gadget() {
  echo "[gadget] 重建前: $(usb_state)"
  if [ -d $G ]; then (cd /etc/usb/gadget && sh usb_gadget.sh -s); fi
  sleep 1
  cleanup_gadget
  (cd /etc/usb/gadget && sh usb_gadget.sh -c "mtp adb")
  sleep 1
  echo "[gadget] 重建后: $(usb_state)"
}

start_wifi() {
  /etc/init.d/wifi_module start 2>/dev/null
  /etc/init.d/wifi_sta start 2>/dev/null
}

sync_time_once() {
  d=$(printf 'HEAD / HTTP/1.0\r\nHost: www.baidu.com\r\n\r\n' | nc -w 4 www.baidu.com 80 2>/dev/null | grep -i '^Date:' | head -1 | sed 's/^[Dd]ate: //; s/\r//')
  [ -n "$d" ] || return 1
  iso=$(echo "$d" | sed 's/,//g' | awk '{m["Jan"]=1;m["Feb"]=2;m["Mar"]=3;m["Apr"]=4;m["May"]=5;m["Jun"]=6;m["Jul"]=7;m["Aug"]=8;m["Sep"]=9;m["Oct"]=10;m["Nov"]=11;m["Dec"]=12; printf "%s-%02d-%02d %s", $4, m[$3], $2, $5}')
  [ -n "$iso" ] || return 1
  date -u -s "$iso" >/dev/null 2>&1 || return 1
  hwclock -w -u >/dev/null 2>&1
  echo "[time] synced $iso (hwclock -w -u rc=$?)"
  return 0
}

# 等 S65 的 mtp+adb gadget（已由 pre_run 覆盖 S65）初始化完成
sleep 8
mountpoint -q /sys/kernel/config || mount -t configfs none /sys/kernel/config
if pidof adbd >/dev/null 2>&1 && [ -d $G/functions/ffs.adb ] && [ "$(cat $G/UDC 2>/dev/null)" = "$UDC" ]; then
  echo "[gadget] 开机 gadget 已含 adb，跳过重建: $(usb_state)"
else
  echo "[gadget] 开机状态异常，执行重建"
  rebuild_gadget
fi

# WiFi
start_wifi

# 背光亮起
echo 10 > /sys/class/backlight/pwm4_backlight/brightness

# OTA 健康检查：有新版本待验证时清掉旧 boot_ok，等新面板写入
if [ -f "$P/update/pending" ]; then
  echo "[ota] 检测到待验证升级: $(cat $P/update/pending 2>/dev/null | tr '\n' ' ')"
  rm -f "$P/boot_ok"
fi

# 启动面板
setsid $P/panel </dev/null >/dev/null 2>&1 &

# DHCP + 校时（开机先尽快校一次，之后每小时复校写回 RTC）
(
  sleep 3
  # 1) 等 WiFi 关联并拿 IP
  for i in $(seq 1 15); do
    if ifconfig wlan0 2>/dev/null | grep -q "inet addr"; then break; fi
    udhcpc -n -T 3 -t 2 -i wlan0 -p /var/run/udhcpc_wlan0.pid -x hostname:$HOST >/dev/null 2>&1
    sleep 2
  done
  # 2) 校时 + RTC；首次最多重试 10 次，之后每 60 秒复校（RTC 实测漂移约 -5.5s/分钟）
  first=1
  while true; do
    ok=0
    if [ "$first" = 1 ]; then tries=10; else tries=3; fi
    i=1
    while [ $i -le $tries ]; do
      if sync_time_once; then ok=1; break; fi
      sleep 4
      i=$((i + 1))
    done
    [ "$ok" = 1 ] || echo "[time] 校时未成功，稍后重试"
    first=0
    sleep 60
  done
) &

# 常驻守护
last_usb_state=""
pending_tries=0
while true; do
  sleep 4
  if ! pidof panel >/dev/null 2>&1; then
    if [ -f "$P/update/pending" ]; then
      rm -f "$P/boot_ok"
    fi
    echo "[keep] panel 掉线，重启 $(date)"
    echo 10 > /sys/class/backlight/pwm4_backlight/brightness
    setsid $P/panel </dev/null >/dev/null 2>&1 &
    continue
  fi
  if [ -f "$P/update/pending" ]; then
    if [ -f "$P/boot_ok" ]; then
      echo "[ota] 新版本启动成功: $(cat $P/boot_ok 2>/dev/null)"
      rm -f "$P/update/pending" "$P/boot_ok"
      pending_tries=0
    else
      pending_tries=$((pending_tries + 1))
      echo "[ota] 等待新版本健康标记 ($pending_tries/6)"
      if [ "$pending_tries" -ge 6 ]; then
        echo "[ota] 新版本未通过健康检查，自动回滚 $(date)"
        if [ -f "$P/panel.prev" ]; then
          cp "$P/panel.prev" "$P/panel.new" && chmod 755 "$P/panel.new" && mv "$P/panel.new" "$P/panel"
        fi
        if [ -f "$P/release.json.prev" ]; then
          cp "$P/release.json.prev" "$P/release.json.new" && mv "$P/release.json.new" "$P/release.json"
        fi
        rm -f "$P/update/pending" "$P/boot_ok"
        pending_tries=0
        killall -9 panel 2>/dev/null
        sleep 1
        continue
      fi
    fi
  else
    pending_tries=0
  fi
  cur_usb=$(usb_state)
  if [ "$cur_usb" != "$last_usb_state" ]; then
    echo "[usb] $cur_usb"
    last_usb_state="$cur_usb"
  fi
  if ! pidof adbd >/dev/null 2>&1; then
    echo "[keep] adbd 掉线 $(date) $(usb_state)"
    dmesg 2>/dev/null | grep -i -E "usb|gadget|udc|nx_usb" | tail -8
    rebuild_gadget
  elif [ "$(cat $G/UDC 2>/dev/null)" != "$UDC" ]; then
    echo "[keep] UDC 未绑定，重新绑定 $(date) $(usb_state)"
    echo $UDC > $G/UDC 2>/dev/null
  fi
  if ! pidof wpa_supplicant >/dev/null 2>&1; then
    echo "[keep] wpa_supplicant 掉线，重启 $(date)"
    start_wifi
  fi
  log_rotate
done
