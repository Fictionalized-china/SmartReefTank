/**
 * SmartReefTank 微信小程序 - 全局入口
 *
 * 通信模式:
 *   Phase A (当前): MQTT over WSS 通过 tap041120.online Cloudflare 代理
 *   Phase B (备案后): wx.request 调后端 API
 *
 * 域名:
 *   socket 合法域名: wss://mqtt.tap041120.online
 *   配置路径: 微信公众平台 → 开发管理 → 开发设置 → 服务器域名
 */

App({
    onLaunch() {
        console.log('[SmartReef] Mini Program launched v2.0');

        /* 读取已绑定设备列表 */
        this._loadBoundDevices();

        /* 读取上次连接的设备 */
        const lastDeviceId = wx.getStorageSync('last_device_id');
        if (lastDeviceId) {
            this.globalData.currentDeviceId = lastDeviceId;
        }
    },

    /* ========== 设备管理 ========== */

    /** 从本地存储加载已绑定设备列表 */
    _loadBoundDevices() {
        let devices = wx.getStorageSync('bound_devices');
        if (!devices || !Array.isArray(devices)) {
            /* 兼容旧版单设备存储 */
            const old = wx.getStorageSync('bound_device');
            if (old) {
                devices = [{
                    device_id: old.device_id,
                    reg_code: old.reg_code || '',
                    name: old.device_id,
                    bound_at: old.bound_at || Date.now(),
                    last_connected: 0
                }];
                wx.setStorageSync('bound_devices', devices);
                wx.removeStorageSync('bound_device');
            } else {
                devices = [];
                wx.setStorageSync('bound_devices', devices);
            }
        }
        this.globalData.boundDevices = devices;
    },

    /** 保存设备到列表（新增或更新） */
    saveDevice(device) {
        const devices = this.globalData.boundDevices || [];
        const idx = devices.findIndex(d => d.device_id === device.device_id);
        if (idx >= 0) {
            devices[idx] = { ...devices[idx], ...device, bound_at: Date.now() };
        } else {
            devices.push({
                device_id: device.device_id,
                reg_code: device.reg_code || '',
                name: device.name || device.device_id,
                bound_at: Date.now(),
                last_connected: 0
            });
        } 
        this.globalData.boundDevices = devices;
        wx.setStorageSync('bound_devices', devices);
    },

    /** 删除设备 */
    removeDevice(deviceId) {
        const devices = (this.globalData.boundDevices || [])
            .filter(d => d.device_id !== deviceId);
        this.globalData.boundDevices = devices;
        wx.setStorageSync('bound_devices', devices);
    },

    /** 更新设备最后连接时间 */
    updateLastConnected(deviceId) {
        const devices = this.globalData.boundDevices || [];
        const idx = devices.findIndex(d => d.device_id === deviceId);
        if (idx >= 0) {
            devices[idx].last_connected = Date.now();
            wx.setStorageSync('bound_devices', devices);
        }
    },

    globalData: {
        /* ---- 通信模式 ---- */
        COMM_MODE: 'mqtt',

        /* ---- 正式模式: 需先配对设备 ---- */
        TEST_MODE: false,

        /* ---- MQTT WSS 代理: 通过 tap041120.online 规避未备案域名拦截 ---- */
        /* 硬件端仍直连 broker-cn.emqx.io:1883 (TCP), 小程序走 Cloudflare Worker */
        mqttHost: 'mqtt.tap041120.online',
        mqttPort: 443,
        mqttUser: '',
        mqttPass: '',

        /* ---- 后端 API (Phase B, 备案后启用) ---- */
        API_BASE: '',

        /* ---- 设备管理 ---- */
        currentDeviceId: '',
        boundDevices: [],

        /* ---- MQTT 主题 ---- */
        mqttTopicData: '',
        mqttTopicCommand: '',
        mqttTopicStatus: '',

        /* ---- 传感器缓存 ---- */
        sensorData: {
            temperature: '--',
            ph: '--',
            water: '--',
            light: false,
            heater: false,
            pump: false,
            time: '--:--'
        }
    }
});
