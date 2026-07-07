#!/usr/bin/env python3
"""
墨水屏图片轮播 - 自动扫描 images/ 文件夹，逐图全屏轮播

功能说明：
1. 启动时及每轮开始时自动扫描 images/ 目录下所有图片（.jpg/.jpeg/.png/.bmp）
   非 JPEG 格式自动转换为 JPEG 并删除原文件，新增图片下一轮自动生效。
2. 每张图全屏发送到设备，显示 DELAY 秒后切换下一张，无限循环。
3. 使用 multipart/form-data 发送（files= 参数），触发固件 upload 回调。
4. 禁用系统代理，lilygo.local 是局域网 mDNS 设备，不能走 HTTP 代理。
5. 依赖：pip install requests pillow
"""

import requests
import time
from pathlib import Path

# ── 配置 ──────────────────────────────────────────────────────────────────────
DEVICE_URL = "http://lilygo.local/show"
IMAGE_DIR  = Path("images")                        # 图片目录（相对脚本位置）
IMAGE_EXTS = {".jpg", ".jpeg", ".png", ".bmp"}    # 支持的图片格式
DELAY      = 4     # 每张图显示秒数（墨水屏刷新约需 4-8 秒）
TIMEOUT    = 30    # 单次请求超时（秒）

# 全屏布局参数
FULLSCREEN = {"x": 0, "y": 0, "width": 960, "height": 540}

# 禁用代理 —— lilygo.local 是局域网 mDNS 设备，不能走 HTTP 代理
NO_PROXY   = {"http": None, "https": None}
# ─────────────────────────────────────────────────────────────────────────────


def convert_to_jpeg(directory: Path) -> None:
    """将目录中所有非 JPEG 图片（PNG/BMP 等）转换为 JPEG，并删除原文件。
    依赖 Pillow：pip install pillow
    """
    try:
        from PIL import Image
    except ImportError:
        print("⚠ 未安装 Pillow，跳过格式转换。请运行：pip install pillow")
        return

    non_jpeg = [
        p for p in directory.iterdir()
        if p.is_file() and p.suffix.lower() in IMAGE_EXTS
        and p.suffix.lower() not in {".jpg", ".jpeg"}
    ]

    if not non_jpeg:
        return

    print(f"🔄 发现 {len(non_jpeg)} 张非 JPEG 图片，开始转换...")
    for src in non_jpeg:
        dst = src.with_suffix(".jpg")
        try:
            with Image.open(src) as img:
                # 转换为 RGB（PNG 可能含 Alpha 通道，JPEG 不支持）
                rgb = img.convert("RGB")
                rgb.save(dst, "JPEG", quality=95)
            src.unlink()  # 删除原文件
            print(f"  ✓ {src.name}  →  {dst.name}  (已删除原文件)")
        except Exception as e:
            print(f"  ✗ {src.name} 转换失败: {e}")


def scan_images(directory: Path) -> list:
    """扫描目录，返回按文件名排序的 JPEG 图片路径列表"""
    if not directory.exists():
        return []
    return sorted(
        p for p in directory.iterdir()
        if p.is_file() and p.suffix.lower() in {".jpg", ".jpeg"}
    )


def send_image(image_path: Path) -> bool:
    """将图片全屏发送到设备，成功返回 True"""
    try:
        image_data = image_path.read_bytes()

        response = requests.post(
            DEVICE_URL,
            files={"file": (image_path.name, image_data, "image/jpeg")},
            params=FULLSCREEN,
            proxies=NO_PROXY,
            timeout=TIMEOUT,
        )
        response.raise_for_status()
        return True
    except Exception as e:
        print(f"    ✗ 发送失败: {e}")
        return False


def main():
    print(f"设备: {DEVICE_URL}")
    print(f"图片目录: {IMAGE_DIR.resolve()}")
    print(f"显示间隔: {DELAY} 秒")
    print(f"超时: {TIMEOUT} 秒")
    print("按 Ctrl+C 停止\n")

    # 启动时先做一次转换
    convert_to_jpeg(IMAGE_DIR)

    cycle = 0
    try:
        while True:
            # 每轮开始时重新扫描并转换，自动感知新增图片
            convert_to_jpeg(IMAGE_DIR)
            images = scan_images(IMAGE_DIR)

            if not images:
                print(f"⚠ 未找到图片，目录: {IMAGE_DIR.resolve()}  5 秒后重试...")
                time.sleep(5)
                continue

            cycle += 1
            print(f"─── 第 {cycle} 轮 | 共 {len(images)} 张图片 ───")

            for idx, img_path in enumerate(images, 1):
                size_kb = img_path.stat().st_size / 1024
                print(f"  [{idx}/{len(images)}] {img_path.name} ({size_kb:.1f} KB) ", end="", flush=True)

                if send_image(img_path):
                    print("✓")
                    time.sleep(DELAY)
                else:
                    time.sleep(1)  # 失败后短暂等待再继续

            print()

    except KeyboardInterrupt:
        print(f"\n已停止（完成 {cycle} 轮）")


if __name__ == "__main__":
    main()
