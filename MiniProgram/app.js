/**
 * SmartReefTank 微信小程序 - 全局入口
 *
 * 通信模式:
 *   Phase A (当前): MQTT over WSS 直连 EMQX Cloud
 *   Phase B (备案后): wx.request 调后端 API
 *
 * 真机调试 WSS 域名:
 *   需在微信公众平台 → 开发管理 → 开发设置 → 服务器域名
 *   添加 socket 合法域名: wss://broker-cn.emqx.io
 *   若域名未备案，可使用开发版 + 不校验域名模式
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
        COMM_MODE: 'mqtt',        // 'mqtt' = MQTT 直连, 'api' = 后端代理

        /* ---- 正式模式: 需先配对设备 ---- */
        TEST_MODE: false,

        /* ---- EMQX 公共 Broker 国内节点 (Phase A) ---- */
        /* TCP 1883 (硬件) + WSS 8084 (小程序), 无需认证 */
        mqttHost: 'broker-cn.emqx.io',
        mqttPort: 8084,                     // WSS 端口
        mqttUser: '',                       // 公共 Broker 无需认证
        mqttPass: '',

        /* ---- 后端 API (Phase B, 备案后启用) ---- */
        API_BASE: '',                       // 如: 'https://smartreef.onrender.com'

        /* ---- 设备管理 ---- */
        currentDeviceId: '',                // 当前连接的设备 ID
        boundDevices: [],                   // [{ device_id, reg_code, name, bound_at, last_connected }]

        /* ---- MQTT 主题 ---- */
        mqttTopicData: '',                  // smartreef/{id}/data (动态)
        mqttTopicCommand: '',               // smartreef/{id}/command (动态)
        mqttTopicStatus: '',                // smartreef/{id}/status (动态)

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
