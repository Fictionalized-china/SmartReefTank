/**
 * API 客户端 (Phase B - 备案后启用)
 *
 * 当小程序备案完成，将 COMM_MODE 切换为 'api'，
 * 所有通信通过 Render 后端中转。
 */

const app = getApp();

const API = {
    /**
     * 基础请求
     */
    _request(method, path, data) {
        const base = app.globalData.API_BASE;
        if (!base) {
            console.warn('[API] API_BASE 未配置');
            return Promise.reject('API_BASE 未配置');
        }
        return new Promise((resolve, reject) => {
            wx.request({
                url: base + path,
                method: method,
                data: data,
                header: { 'Content-Type': 'application/json' },
                success: (res) => {
                    if (res.statusCode === 200) resolve(res.data);
                    else reject(res.data);
                },
                fail: (err) => reject(err)
            });
        });
    },

    /** 微信登录 */
    login(code) {
        return this._request('POST', '/api/login', { code });
    },

    /** 设备配对 */
    bind(deviceId, regCode) {
        return this._request('POST', '/api/bind', { device_id: deviceId, reg_code: regCode });
    },

    /** 获取已绑定设备 */
    getDevices() {
        return this._request('GET', '/api/devices');
    },

    /** 下发命令 */
    sendCommand(deviceId, cmd) {
        return this._request('POST', '/api/command', { device_id: deviceId, cmd: cmd });
    },

    /** 获取设备最新数据 */
    getData(deviceId) {
        return this._request('GET', `/api/data/${deviceId}`);
    },

    /** 获取历史数据 */
    getHistory(deviceId, hours) {
        return this._request('GET', `/api/history/${deviceId}?hours=${hours || 24}`);
    }
};

module.exports = API;
