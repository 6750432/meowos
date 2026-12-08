# MeowOS GPU / VFIO 资料（TERRA）

> 状态：**暂缓**。先走 CPU 软解；等有时间再折腾 VFIO。
> 机器：TERRA，Linux 7.0.0-44-generic，Dell 主板。

## 1. 硬件清单

```text
CPU: Intel Core i7-6700 @ 3.40GHz
iGPU: 00:02.0 Intel Skylake-S GT2 [HD Graphics 530] [8086:1912]
dGPU: 01:00.0 NVIDIA TU106 [GeForce RTX 2060 Rev. A] [10de:1f08]
     01:00.1 NVIDIA TU106 HDMI Audio [10de:10f9]
     01:00.2 NVIDIA TU106 USB 3.1 Host Controller [10de:1ada]
     01:00.3 NVIDIA TU106 USB Type-C UCSI Controller [10de:1adb]
```

## 2. 当前 IOMMU 分组

GPU 相关设备都在 **group 1**：

```text
group 1:
  00:01.0  PCIe root port
  01:00.0  RTX 2060
  01:00.1  HDMI Audio
  01:00.2  USB 3.1
  01:00.3  USB-C UCSI
```

结论：

- GPU 四个 function 同组，这点适合直通；
- 但 **root port 00:01.0 也在同组**，不算完全干净；
- 宿主音频 `00:1f.3` 在 group 7，和 GPU 无关，不要直通它。

## 3. 内核参数

当前 cmdline 没有显式 IOMMU 参数：

```text
BOOT_IMAGE=/boot/vmlinuz-7.0.0-44-generic root=... ro quiet splash
```

建议（**现在不要改**，等折腾 VFIO 时再改）：

```text
intel_iommu=on iommu=pt
```

如果 group 1 拆不开，再测试：

```text
pcie_acs_override=downstream,multifunction
```

注意：ACS override 会削弱 IOMMU 隔离，只建议自己的机器测试。

修改后：

```bash
sudo update-grub
sudo update-initramfs -u
sudo reboot
```

复查：

```bash
find /sys/kernel/iommu_groups -type l -printf '%p -> %l\n' | sort
```

目标：`00:01.0` 和 `01:00.0/.1/.2/.3` 分到不同组。

## 4. 宿主走 iGPU 的方案（推荐）

目标：

```text
宿主桌面 -> Intel HD 530
RTX 2060 + Audio + USB-C -> VFIO 直通给 MeowOS VM
显示器 HDMI -> RTX 2060
```

步骤：

1. BIOS 打开 `Integrated Graphics` / `Intel Multi-Display` / `Primary Display = iGPU/Auto`；
2. 显示器插主板 HDMI/DP；
3. 检查：

```bash
lspci -nnk -s 00:02.0
ls /sys/class/drm
xrandr --listproviders
```

4. Ubuntu 可能需要：

```bash
sudo prime-select intel
```

确认宿主桌面真的跑在 iGPU 上，再把 2060 交给 VFIO。

## 5. 绑定 vfio-pci

四个 function 建议一起绑定：

```text
10de:1f08  RTX 2060
10de:10f9  HDMI Audio
10de:1ada  USB 3.1
10de:1adb  UCSI
```

临时测试：

```bash
sudo modprobe vfio-pci
echo 10de 1f08 | sudo tee /sys/bus/pci/drivers/vfio-pci/new_id
echo 10de 10f9 | sudo tee /sys/bus/pci/drivers/vfio-pci/new_id
echo 10de 1ada | sudo tee /sys/bus/pci/drivers/vfio-pci/new_id
echo 10de 1adb | sudo tee /sys/bus/pci/drivers/vfio-pci/new_id
```

持久化：

```bash
sudo tee /etc/modprobe.d/vfio.conf <<'EOF'
options vfio-pci ids=10de:1f08,10de:10f9,10de:1ada,10de:1adb
EOF
```

宿主不用 NVIDIA 桌面时再 blacklist：

```text
blacklist nouveau
blacklist nvidia
blacklist nvidia_drm
blacklist nvidia_modeset
```

不要 blacklist `i915`。

```bash
sudo update-initramfs -u
sudo reboot
```

## 6. QEMU 直通 MeowOS

先用 **SeaBIOS**，因为当前 MeowOS 是 BIOS/MBR + stage2 `int 10h`：

```bash
sudo qemu-system-x86_64 \
  -enable-kvm -machine q35 -m 8G \
  -vga none -display none -serial stdio \
  -device vfio-pci,host=01:00.0,multifunction=on,x-vga=on \
  -device vfio-pci,host=01:00.1 \
  -device vfio-pci,host=01:00.2 \
  -device vfio-pci,host=01:00.3 \
  -drive file=v1.0-core/build/meowos64.img,format=raw,if=ide \
  -boot c
```

要点：

- `-vga none`；
- `x-vga=on` 只加在 `01:00.0`；
- HDMI 接 RTX 2060；
- `-display none`，画面从物理 GPU 出；
- `-serial stdio` 看 MeowOS 串口。

如果 SeaBIOS 能跑 NVIDIA VBIOS，MeowOS 的 VGA/BMP 画面可以从 HDMI 出。

## 7. 如果黑屏

说明 guest 固件没把 GPU 点成 framebuffer。下一步：

```text
OVMF + UEFI GOP
  -> 640x480/1024x768 32bpp framebuffer
  -> MeowOS UEFI loader
  -> 内核写 32bpp framebuffer
```

不是 KMS。KMS 是 Linux DRM 的内核模式设置框架，需要驱动；GOP 是固件直接给的 framebuffer。

## 8. 单显卡兜底

如果 iGPU 没有输出/BIOS 不能开：

- 宿主停显示管理器；
- 卸载 nvidia；
- 绑定 vfio；
- QEMU 直通；
- 显示器给 guest；
- 宿主用 SSH 控制；
- VM 关机后重新绑定 nvidia 并启动显示管理器。

## 9. 风险

- root port 同组，ACS override 有安全代价；
- NVIDIA 消费卡可能需要 vBIOS/ROM，老驱动有 Code 43；
- USB-C/UCSI 同组，MeowOS 不用但可能影响 group 绑定；
- `x-vga=on` 只能给一个 GPU；
- 单显卡直通宿主会失去显示；
- OVMF 没有该卡 GOP 时仍然黑屏；
- 直通后 guest 没有驱动也可以用固件 framebuffer，但热插拔/分辨率切换不要指望。

## 10. 结论

```text
现在：CPU 软解优先，VFIO 暂缓。
以后：BIOS 开 iGPU -> 宿主走 HD 530 -> ACS 拆 root port
      -> 绑定 2060 四 function -> SeaBIOS/x-vga 试 MeowOS
      -> 黑屏再补 UEFI GOP。
```
