# st7789-mosaic

DRM/KMS driver: 3 panel ST7789V (3 bus SPI) -> 1 man hinh 320x510 cho Wayland.
Nham kernel 6.18 (Raspberry Pi OS Trixie, Pi 5). CHUA duoc build thu — xem muc cuoi.

## Cai dat
```bash
sudo apt install linux-headers-rpi-2712 device-tree-compiler build-essential
make
sudo make install
```

## /boot/firmware/config.txt
Bo cac dong spidev cu, dung overlay SPI cua Pi nhung TAT node spidev:
```
dtoverlay=spi0-1cs,cs0-spidev=disabled
dtoverlay=spi1-1cs,cs0-spidev=disabled
dtoverlay=spi5-1cs,cs0-spidev=disabled
dtoverlay=st7789-mosaic
```
Kiem tra ten tham so: `dtoverlay -h spi0-1cs`. Khong con /dev/spidev0.0 la dung.
Sua `st7789-mosaic-overlay.dts` neu pin / backlight / offset khac.

## Chay thu
```bash
sudo modprobe st7789_mosaic
dmesg | grep -i -E "mosaic|st7789"
ls -l /dev/dri/by-path /dev/fb*
sudo sh -c 'cat /dev/urandom > /dev/fb0'     # fb cua mosaic (co the la fb1)
```
Tu nap khi boot: `echo st7789_mosaic | sudo tee /etc/modules-load.d/st7789-mosaic.conf`

## Compositor (labwc)
Neu labwc chon nham card, dat `WLR_DRM_DEVICES=/dev/dri/cardX:/dev/dri/cardY`
voi card render (vc4/v3d) dung TRUOC, card mosaic dung SAU.

## Neu build loi (rat co the xay ra o vai cho)
API DRM doi nhieu giua 6.12 -> 6.18. Cac diem hay vuong:
- `modpost: uses symbol ... from namespace ...` -> them `MODULE_IMPORT_NS("<ten>");`
- chu ky `drm_fb_swab` / `drm_fb_xrgb8888_to_rgb565` / `drm_client_setup`
- `drm_crtc_helper_atomic_check`, `drm_connector_helper_get_modes_fixed` dong header
- `DRM_GEM_SHMEM_DRIVER_OPS` co the doi ten
Copy nguyen van loi gui lai, se sua tiep.
