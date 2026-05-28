/**
 * 设备配对页
 *
 * 两种方式:
 *   1. 扫码: 扫描 LCD 上显示的二维码 (格式: SMARTREEF:device_id:reg_code)
 *   2. 手动: 输入设备 LCD 上显示的 6 位注册码
 *
 * 配对流程:
 *   a) MQTT 扫描附近设备 → 发现 reg_code + device_id
 *   b) 手动输入 reg_code → MQTT 匹配
 *   c) 匹配成功 → 存入 bound_devices
 */

const mqtt = require('../../utils/mqtt');
const app = getApp();

Page({
    data: {
        regCode: '',           // 6 位注册码
        deviceId: '',          // 扫码获取的 device_id
        scanMode: false,       // 扫码模式
        pairing: false,        // 配对中
        result: '',            // 结果提示
        resultOk: false,

        /* MQTT 直连配对 */
        mqttConnected: false,
        foundDevice: null,     // 发现的设备 { device_id, reg_code, model }
        devices: []            // 扫描到的设备列表
    },

    onLoad() {
        this._mqttListeners = {};
    },

    onUnload() {
        if (this._mqttClient) {
            mqtt.disconnect();
        }
    },

    /* ---- 扫码 ---- */
    onScanCode() {
        wx.scanCode({
            scanType: ['qrCode'],
            success: (res) => {
                console.log('[Bind] 扫码结果:', res.result);
                /* 解析: SMARTREEF:device_id:reg_code */
                const parts = res.result.split(':');
                if (parts.length >= 3 && parts[0] === 'SMARTREEF') {
                    this.setData({
                        deviceId: parts[1],
                        regCode: parts[2],
                        scanMode: true
                    });
                    /* 扫码后直接发起 MQTT 配对验证 */
                    this._doPair();
                } else {
                    wx.showToast({ title: '无效的二维码', icon: 'error' });
                }
            },
            fail: () => {
                wx.showToast({ title: '扫码取消', icon: 'none' });
            }
        });
    },

    /* ---- 手动输入注册码 ---- */
    onRegCodeInput(e) {
        let val = e.detail.value.replace(/\D/g, '').slice(0, 6);
        this.setData({ regCode: val });
    },

    /* ---- MQTT 扫描附近设备 ---- */
    onScanMQTT() {
        this.setData({ devices: [], pairing: true, result: '' });

        /* 连接公共 Broker，订阅 smartreef/+/status 发现所有设备 */
        mqtt.connect(
            app.globalData.mqttHost,
            app.globalData.mqttPort,
            { status: 'smartreef/+/status' },
            { username: app.globalData.mqttUser, password: app.globalData.mqttPass }
        );

        mqtt.onStatus((data) => {
            console.log('[Bind] 发现设备状态:', data);
            /* data._topic 格式: smartreef/{device_id}/status */
            const topic = data._topic || '';
            const parts = topic.split('/');
            const deviceId = (parts.length >= 3) ? parts[1] : '';

            if (data.reg_code && deviceId) {
                const devs = this.data.devices;
                const exists = devs.find(d => d.device_id === deviceId);
                if (!exists) {
                    devs.push({
                        device_id: deviceId,
                        reg_code: data.reg_code,
                        model: data.model || 'Unknown',
                        online: data.online
                    });
                    this.setData({ devices: devs });
                } else {
                    /* 更新在线状态 */
                    const idx = devs.findIndex(d => d.device_id === deviceId);
                    if (idx >= 0) {
                        devs[idx].online = data.online;
                        this.setData({ devices: devs });
                    }
                }
            }
        });

        mqtt.onConnect((status) => {
            this.setData({ mqttConnected: status });
        });

        /* 12 秒后停止扫描 */
        setTimeout(() => {
            this.setData({ pairing: false });
            if (this.data.devices.length === 0) {
                wx.showToast({ title: '未发现设备，请检查硬件是否在线', icon: 'none', duration: 3000 });
            }
        }, 12000);
    },

    /* ---- 选择发现的设备 ---- */
    onSelectDevice(e) {
        const idx = e.currentTarget.dataset.index;
        const dev = this.data.devices[idx];
        this.setData({ regCode: dev.reg_code, deviceId: dev.device_id });
    },

    /* ---- 执行配对 ---- */
    onPair() {
        if (this.data.regCode.length !== 6) {
            wx.showToast({ title: '请输入 6 位注册码', icon: 'none' });
            return;
        }
        this._doPair();
    },

    _doPair() {
        this.setData({ pairing: true, result: '' });

        /* 如果扫描列表里已有匹配设备，直接配对 */
        const matched = this.data.devices.find(
            d => d.reg_code === this.data.regCode
        );
        if (matched) {
            this._onPairSuccess(matched.device_id, matched.reg_code);
            return;
        }

        /* 否则通过 MQTT 扫描验证 */
        this._pairMQTT();
    },

    /* MQTT 配对: 订阅 smartreef/+/status 找到注册码匹配的设备 */
    _pairMQTT() {
        let found = false;
        const targetRegCode = this.data.regCode;

        /* 重新连接以确保订阅生效 */
        mqtt.disconnect();
        mqtt.connect(
            app.globalData.mqttHost,
            app.globalData.mqttPort,
            { status: 'smartreef/+/status' },
            { username: app.globalData.mqttUser, password: app.globalData.mqttPass }
        );

        const handler = (data) => {
            if (found) return;
            if (data.reg_code === targetRegCode) {
                found = true;
                const topic = data._topic || '';
                const parts = topic.split('/');
                const deviceId = (parts.length >= 3) ? parts[1] : ('dev_' + targetRegCode);

                this._onPairSuccess(deviceId, targetRegCode);
            }
        };

        mqtt.onStatus(handler);

        /* 连接成功后等待设备定时上报 status */
        mqtt.onConnect((ok) => {
            if (ok) {
                console.log('[Bind] MQTT 已连接，等待设备 status 上报...');
            }
        });

        /* 12 秒超时 (ESP32 每 10 秒上报一次 status) */
        setTimeout(() => {
            if (!found) {
                this.setData({
                    pairing: false,
                    result: '配对失败: 未找到注册码匹配的设备',
                    resultOk: false
                });
                mqtt.disconnect();
            }
        }, 12000);
    },

    /* 配对成功 */
    _onPairSuccess(deviceId, regCode) {
        app.saveDevice({
            device_id: deviceId,
            reg_code: regCode,
            name: deviceId
        });

        this.setData({
            pairing: false,
            deviceId: deviceId,
            result: '配对成功! 设备: ' + deviceId,
            resultOk: true
        });

        mqtt.disconnect();

        wx.showToast({ title: '配对成功', icon: 'success' });
        setTimeout(() => {
            wx.switchTab({ url: '/pages/home/home' });
        }, 1500);
    }
});
