/**
 * 监控详情页 - 海缸数据监控 & 控制
 *
 * 通过 URL 参数接收 deviceId，连接指定设备的 MQTT 主题。
 * 非 TabBar 页面，从首页设备列表点击进入。
 */

const mqtt = require('../../utils/mqtt');
const API = require('../../utils/api');
const app = getApp();

Page({
    data: {
        /* 设备信息 */
        deviceId: '',
        deviceName: '',

        /* 传感器 */
        temperature: '--.-',
        ph: '--.-',
        water: '--',
        light: false,
        heater: false,
        pump: false,
        time: '--:--',

        /* 连接状态 */
        connected: false,
        debugMode: false,       // 调试模式标志

        /* 控制按钮加载状态 */
        btnLoading: {
            light: false,
            heater: false,
            pump: false
        }
    },

    onLoad(options) {
        /* 接收页面参数 */
        const deviceId = options.deviceId || '';
        const deviceName = decodeURIComponent(options.name || deviceId || '未命名设备');
        const isDebug = deviceId === 'test';

        this.setData({
            deviceId,
            deviceName: isDebug ? 'ESP32 Demo (调试)' : deviceName,
            debugMode: isDebug
        });

        /* 设置导航标题 */
        wx.setNavigationBarTitle({
            title: isDebug ? '调试模式' : deviceName
        });

        /* 保存当前设备 (调试模式不记录) */
        if (!isDebug) {
            app.globalData.currentDeviceId = deviceId;
            wx.setStorageSync('last_device_id', deviceId);
        }

        /* 初始化连接 */
        const mode = app.globalData.COMM_MODE;
        console.log('[Monitor] 通信模式:', mode, '设备:', deviceId);

        if (mode === 'mqtt') {
            this._initMQTT();
        } else {
            this._initAPI();
        }
    },

    onShow() {
        /* 时间刷新 */
        this.setData({ time: this._formatTime() });
        this._timeTimer = setInterval(() => {
            this.setData({ time: this._formatTime() });
        }, 30000);
    },

    onHide() {
        if (this._timeTimer) {
            clearInterval(this._timeTimer);
            this._timeTimer = null;
        }
    },

    onUnload() {
        if (this._timeTimer) {
            clearInterval(this._timeTimer);
        }
        if (app.globalData.COMM_MODE === 'mqtt') {
            mqtt.disconnect();
        }
    },

    onPullDownRefresh() {
        this.setData({ connected: false });
        if (app.globalData.COMM_MODE === 'mqtt') {
            mqtt.disconnect();
            this._initMQTT();
        }
        setTimeout(() => wx.stopPullDownRefresh(), 2000);
    },

    /* ================================================================
     * Phase A: MQTT 直连
     * ================================================================ */
    _initMQTT() {
        const deviceId = this.data.deviceId;

        if (!deviceId) {
            console.warn('[Monitor] 无设备 ID，无法连接');
            wx.showToast({ title: '设备信息缺失', icon: 'none' });
            return;
        }

        /* 正式模式: 订阅指定设备的主题 */
        if (deviceId === 'test') {
            /* 调试模式: 订阅 smartreef/test/* */
            console.log('[Monitor] 调试模式: smartreef/test/*');
            const topics = {
                data:     'smartreef/test/data',
                command:  'smartreef/test/command',
                status:   'smartreef/test/status',
                register: 'smartreef/test/register'
            };
            this._doMQTTConnect(topics);
            return;
        }

        const topics = {
            data:     `smartreef/${deviceId}/data`,
            command:  `smartreef/${deviceId}/command`,
            status:   `smartreef/${deviceId}/status`,
            register: `smartreef/${deviceId}/register`
        };

        this._doMQTTConnect(topics);
    },

    /**
     * 执行 MQTT 连接
     */
    _doMQTTConnect(topics) {
        /* 存储到全局 */
        app.globalData.mqttTopicData = topics.data;
        app.globalData.mqttTopicCommand = topics.command;
        app.globalData.mqttTopicStatus = topics.status;

        /* 数据回调 */
        mqtt.onData((data) => {
            this.setData({
                temperature: data.temp != null ? data.temp : '--.-',
                ph: data.ph != null ? data.ph : '--.-',
                water: data.water == 1 ? '正常' : '缺水!',
                light: data.light == true || data.light == 1,
                heater: data.heater == true || data.heater == 1,
                pump: data.pump == true || data.pump == 1,
                time: this._formatTime(),
                connected: true
            });
            /* 同步到全局 */
            app.globalData.sensorData = { ...this.data };
        });

        /* 命令响应回调 */
        mqtt.onCommand((data) => {
            console.log('[Monitor] 设备响应:', data);
            if (data.cmd) {
                const btnMap = {
                    'light_on': 'light', 'light_off': 'light',
                    'heater_on': 'heater', 'heater_off': 'heater',
                    'pump_on': 'pump', 'pump_off': 'pump'
                };
                const key = btnMap[data.cmd];
                if (key) {
                    const bl = { ...this.data.btnLoading };
                    bl[key] = false;
                    this.setData({ btnLoading: bl });
                }
            }
        });

        /* 连接状态 */
        mqtt.onConnect((status) => {
            this.setData({ connected: status });
            if (status) {
                app.updateLastConnected(this.data.deviceId);
            }
        });

        /* 发起连接 */
        mqtt.connect(
            app.globalData.mqttHost,
            app.globalData.mqttPort,
            topics,
            { username: app.globalData.mqttUser, password: app.globalData.mqttPass }
        );
    },

    /* ================================================================
     * Phase B: 后端 API 代理 (备案后)
     * ================================================================ */
    _initAPI() {
        const deviceId = this.data.deviceId;
        if (!deviceId) {
            wx.showToast({ title: '设备信息缺失', icon: 'none' });
            return;
        }
        /* TODO: 定时轮询 /api/data/:id */
    },

    /* ================================================================
     * 控制按钮
     * ================================================================ */
    _sendCommand(cmd) {
        const mode = app.globalData.COMM_MODE;

        const keyMap = {
            light_on: 'light', light_off: 'light',
            heater_on: 'heater', heater_off: 'heater',
            pump_on: 'pump', pump_off: 'pump'
        };
        const key = keyMap[cmd];
        if (key) {
            const bl = { ...this.data.btnLoading };
            bl[key] = true;
            this.setData({ btnLoading: bl });
        }

        if (mode === 'mqtt') {
            mqtt.publishCommand({ cmd: cmd });
        } else {
            API.sendCommand(this.data.deviceId, cmd)
                .then(() => {
                    wx.showToast({ title: '命令已发送', icon: 'success' });
                })
                .catch(err => {
                    wx.showToast({ title: '发送失败', icon: 'error' });
                });
        }

        /* 3 秒后自动取消 loading */
        if (key) {
            setTimeout(() => {
                const bl = { ...this.data.btnLoading };
                bl[key] = false;
                this.setData({ btnLoading: bl });
            }, 3000);
        }
    },

    onLightTap() {
        const cmd = this.data.light ? 'light_off' : 'light_on';
        this._sendCommand(cmd);
    },
    onHeaterTap() {
        const cmd = this.data.heater ? 'heater_off' : 'heater_on';
        this._sendCommand(cmd);
    },
    onPumpTap() {
        const cmd = this.data.pump ? 'pump_off' : 'pump_on';
        this._sendCommand(cmd);
    },

    /* 断开连接 */
    onDisconnect() {
        if (app.globalData.COMM_MODE === 'mqtt') {
            mqtt.disconnect();
        }
        this.setData({ connected: false });
        wx.showToast({ title: '已断开连接', icon: 'none' });
        /* 返回首页 */
        setTimeout(() => {
            wx.navigateBack();
        }, 800);
    },

    /* ================================================================
     * 工具
     * ================================================================ */
    _formatTime() {
        const now = new Date();
        const h = String(now.getHours()).padStart(2, '0');
        const m = String(now.getMinutes()).padStart(2, '0');
        return `${h}:${m}`;
    }
});
