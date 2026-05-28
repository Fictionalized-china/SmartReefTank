/**
 * 首页 - 设备列表
 *
 * 显示所有已绑定的设备，支持一键连接和删除。
 * 点击设备卡片进入监控详情页。
 */

const app = getApp();

Page({
    data: {
        devices: []
    },

    onLoad() {
        this._refreshList();
    },

    onShow() {
        /* 每次显示时刷新列表 */
        this._refreshList();
    },

    onPullDownRefresh() {
        this._refreshList();
        wx.stopPullDownRefresh();
    },

    /* 刷新设备列表 */
    _refreshList() {
        const devices = app.globalData.boundDevices || [];
        /* 格式化时间 */
        const list = devices.map(d => ({
            ...d,
            bound_at_text: this._formatTime(d.bound_at),
            last_connected_text: d.last_connected ? this._formatTime(d.last_connected) : '从未'
        }));
        this.setData({ devices: list });
    },

    /* 添加设备 → 跳转配对页 */
    onAddDevice() {
        wx.switchTab({ url: '/pages/bind/bind' });
    },

    /* 一键连接设备 → 进入监控页 */
    onConnectDevice(e) {
        const idx = e.currentTarget.dataset.index;
        const device = this.data.devices[idx];
        if (!device) return;

        /* 更新最后连接时间 */
        app.updateLastConnected(device.device_id);

        /* 跳转到监控页 */
        wx.navigateTo({
            url: `/pages/monitor/monitor?deviceId=${device.device_id}&name=${encodeURIComponent(device.name || device.device_id)}`
        });
    },

    /* 删除设备 */
    onDeleteDevice(e) {
        const idx = e.currentTarget.dataset.index;
        const device = this.data.devices[idx];
        if (!device) return;

        wx.showModal({
            title: '确认删除',
            content: `确定要删除设备「${device.name || device.device_id}」吗？`,
            confirmColor: '#e74c3c',
            success: (res) => {
                if (res.confirm) {
                    app.removeDevice(device.device_id);
                    /* 如果删除的是当前连接的设备，清除状态 */
                    if (app.globalData.currentDeviceId === device.device_id) {
                        app.globalData.currentDeviceId = '';
                        wx.removeStorageSync('last_device_id');
                    }
                    this._refreshList();
                    wx.showToast({ title: '已删除', icon: 'success' });
                }
            }
        });
    },

    /* 格式化时间戳为可读文本 */
    _formatTime(ts) {
        if (!ts) return '未知';
        const d = new Date(ts);
        const now = new Date();
        const diff = now - d;

        /* 1 分钟内 */
        if (diff < 60000) return '刚刚';
        /* 1 小时内 */
        if (diff < 3600000) return Math.floor(diff / 60000) + ' 分钟前';
        /* 今天 */
        if (d.toDateString() === now.toDateString()) {
            return '今天 ' + this._pad(d.getHours()) + ':' + this._pad(d.getMinutes());
        }
        /* 昨天 */
        const yesterday = new Date(now);
        yesterday.setDate(yesterday.getDate() - 1);
        if (d.toDateString() === yesterday.toDateString()) {
            return '昨天 ' + this._pad(d.getHours()) + ':' + this._pad(d.getMinutes());
        }
        /* 更早 */
        return (d.getMonth() + 1) + '/' + d.getDate() + ' ' +
               this._pad(d.getHours()) + ':' + this._pad(d.getMinutes());
    },

    _pad(n) {
        return String(n).padStart(2, '0');
    },

    /* 调试模式 → 直连 ESP32 Demo 测试主题 */
    onDebugMode() {
        wx.showModal({
            title: '进入调试模式',
            content: '将连接 smartreef/test/* 测试主题，用于验证 ESP32 Demo 通信链路。继续？',
            confirmText: '进入',
            cancelText: '取消',
            success: (res) => {
                if (res.confirm) {
                    wx.navigateTo({
                        url: '/pages/monitor/monitor?deviceId=test&name=ESP32_Debug'
                    });
                }
            }
        });
    }
});
