#!/usr/bin/env python3
"""
墨水屏图片轮播脚本

使用示例：
    python scripts/image_carousel.py
    
功能：
    - 支持本地图片和网络图片
    - 自定义显示位置和尺寸
    - 无限循环轮播
"""

import requests
import time
import os
from io import BytesIO
from pathlib import Path

# ─── 配置 ─────────────────────────────────────────────────────────────
DEVICE_URL = "http://lilygo.local/show"  # 或使用 IP: http://192.168.x.x/show
SCREEN_WIDTH = 960
SCREEN_HEIGHT = 540
DELAY_SECONDS = 3  # 每张图片显示时间

# ─── 图片配置列表 ───────────────────────────────────────────────────────
# 每个字典包含：
#   - url: 图片路径（本地文件路径或 http URL）
#   - x, y: 显示位置（可选，默认 0,0）
#   - width, height: 显示尺寸（可选，默认全屏）
IMAGES = [
    {
        "url": "images/product.jpg",
        "x": 0,
        "y": 0,
        "width": SCREEN_WIDTH,
        "height": SCREEN_HEIGHT,
        "desc": "Product - 全屏"
    },
    {
        "url": "https://picsum.photos/960/540?random=1",
        "x": 0,
        "y": 0,
        "width": SCREEN_WIDTH,
        "height": SCREEN_HEIGHT,
        "desc": "Random Photo 1 - 全屏"
    },
    {
        "url": "https://picsum.photos/960/540?random=2",
        "x": 0,
        "y": 0,
        "width": SCREEN_WIDTH,
        "height": SCREEN_HEIGHT,
        "desc": "Random Photo 2 - 全屏"
    },
    {
        "url": "https://picsum.photos/480/270?random=3",
        "x": 0,
        "y": 0,
        "width": 480,
        "height": 270,
        "desc": "Random Photo 3 - 左上角小图"
    },
    {
        "url": "https://picsum.photos/480/270?random=4",
        "x": 480,
        "y": 0,
        "width": 480,
        "height": 270,
        "desc": "Random Photo 4 - 右上角小图"
    },
    {
        "url": "https://picsum.photos/480/270?random=5",
        "x": 0,
        "y": 270,
        "width": 480,
        "height": 270,
        "desc": "Random Photo 5 - 左下角小图"
    },
    {
        "url": "https://picsum.photos/480/270?random=6",
        "x": 480,
        "y": 270,
        "width": 480,
        "height": 270,
        "desc": "Random Photo 6 - 右下角小图"
    },
    {
        "url": "https://picsum.photos/320/540?random=7",
        "x": 320,
        "y": 0,
        "width": 320,
        "height": SCREEN_HEIGHT,
        "desc": "Random Photo 7 - 中央竖条"
    },
]


def load_image_data(image_path):
    """加载图片数据（支持本地文件或 HTTP URL）"""
    if image_path.startswith("http://") or image_path.startswith("https://"):
        print(f"  下载图片: {image_path}")
        response = requests.get(image_path, timeout=10)
        response.raise_for_status()
        return response.content
    else:
        # 本地文件
        file_path = Path(image_path)
        if not file_path.exists():
            raise FileNotFoundError(f"文件不存在: {image_path}")
        print(f"  读取本地文件: {image_path}")
        return file_path.read_bytes()


def display_image(image_config):
    """在墨水屏上显示图片"""
    url = image_config["url"]
    x = image_config.get("x", 0)
    y = image_config.get("y", 0)
    width = image_config.get("width", SCREEN_WIDTH)
    height = image_config.get("height", SCREEN_HEIGHT)
    desc = image_config.get("desc", "")

    print(f"\n正在显示: {desc}")
    print(f"  位置: ({x}, {y}), 尺寸: {width}x{height}")

    try:
        # 加载图片数据
        image_data = load_image_data(url)
        print(f"  图片大小: {len(image_data)} bytes")

        # 构建 URL 参数
        params = {
            "x": x,
            "y": y,
            "width": width,
            "height": height,
        }

        # POST 到设备
        print(f"  发送到设备: {DEVICE_URL}")
        response = requests.post(
            DEVICE_URL,
            data=image_data,
            params=params,
            headers={"Content-Type": "application/octet-stream"},
            timeout=30
        )
        response.raise_for_status()
        print(f"  ✓ 显示成功")
        return True

    except FileNotFoundError as e:
        print(f"  ✗ 错误: {e}")
        return False
    except requests.exceptions.RequestException as e:
        print(f"  ✗ 网络错误: {e}")
        return False
    except Exception as e:
        print(f"  ✗ 未知错误: {e}")
        return False


def main():
    """主循环"""
    print("=" * 60)
    print("墨水屏图片轮播")
    print("=" * 60)
    print(f"设备地址: {DEVICE_URL}")
    print(f"图片数量: {len(IMAGES)}")
    print(f"轮播间隔: {DELAY_SECONDS} 秒")
    print(f"按 Ctrl+C 停止\n")

    cycle_count = 0

    try:
        while True:
            cycle_count += 1
            print(f"\n{'─' * 60}")
            print(f"轮播周期 #{cycle_count}")
            print(f"{'─' * 60}")

            for idx, image_config in enumerate(IMAGES, 1):
                print(f"\n[{idx}/{len(IMAGES)}]", end=" ")
                success = display_image(image_config)

                if success:
                    print(f"  等待 {DELAY_SECONDS} 秒...")
                    time.sleep(DELAY_SECONDS)
                else:
                    print(f"  跳过，等待 1 秒...")
                    time.sleep(1)

    except KeyboardInterrupt:
        print("\n\n已停止轮播")
        print(f"总共完成 {cycle_count} 个轮播周期")


if __name__ == "__main__":
    main()
