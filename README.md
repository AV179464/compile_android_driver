# gglwb_mem.ko 在线编译 —— 一加12 (SM8650)

编译匹配 `6.1.141-android14-11-o-ge9a81736fafc` 的 `gglwb_mem.ko` 内核驱动。

## 文件结构

```
├── code/gglwb_mem/          驱动源码
│   ├── gglwb_mem.c
│   ├── gglwb_mem_uapi.h
│   └── Makefile
├── kernel.config            从手机提取的内核配置 (6.1.141)
├── kadeflow.yaml            kade 配置
├── README.md
└── .github/workflows/
    └── kade.yml             GitHub Actions 工作流
```

## 使用方法

1. 新建一个 GitHub 仓库（可以是 private）
2. 把本目录所有文件推到仓库
3. 打开仓库的 **Actions** 标签
4. 选择 **Build gglwb_mem.ko for OnePlus12**
5. 点 **Run workflow**
6. 等 20-40 分钟
7. 在运行结果的 **Artifacts** 里下载 `gglwb_mem-ko`

## 关键参数

| 项 | 值 |
|---|---|
| 内核源码 | `OnePlusOSS/android_kernel_common_oneplus_sm8650` |
| 分支 | `oneplus/sm8650_b_16.0.0_oneplus12` |
| 内核版本 | 6.1.141 |
| 编译器 | clang 17 + LLD 17 |
| 架构 | arm64 |
| 目标 vermagic | `6.1.141-android14-11-o-ge9a81736fafc` |

## 编译成功后

下载 `.ko`，推到手机：

```sh
adb push gglwb_mem.ko /data/local/tmp/
su
insmod /data/local/tmp/gglwb_mem.ko
ls -l /dev/gglwb_mem
```

**验证 vermagic：**

```sh
modinfo /data/local/tmp/gglwb_mem.ko | grep vermagic
```

必须包含 `6.1.141-android14-11-o-ge9a81736fafc`。

## 如果失败

看 Actions 日志里的具体错误：

- **`config 文件缺少`** → 检查 `kernel.config` 是否存在
- **`olddefconfig 失败`** → 配置与源码不匹配，换分支试试
- **`modules_prepare 失败`** → 源码缺依赖，看错误装包
- **`编译驱动失败`** → 驱动源码 API 不兼容，看具体报错
- **`vermagic 不匹配`** → 源码分支不对

### 备选分支

如果 `b_16.0.0_oneplus12` 编译有问题，试：

- `oneplus/sm8650_v_15.0.0_oneplus12`  (6.1.118)
- `oneplus/sm8650_u_14.0.0_oneplus12`  (6.1.57)

## 说明

- 编译全程在 GitHub 云端，不占用本机资源
- 免费额度够用（private 仓库 2000 分钟/月）
- 产物保留 30 天
