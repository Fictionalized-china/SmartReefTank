const app = getApp();

Page({
    data: {
        mqttHost: '',
        mqttPort: 0,
        mqttTopicData: '',
        mqttTopicCommand: '',
        currentDevice: '',
        commMode: '',
        deviceCount: 0
    },

    onShow() {
        this.setData({
            mqttHost: app.globalData.mqttHost || '--',
            mqttPort: app.globalData.mqttPort || '--',
            mqttTopicData: app.globalData.mqttTopicData || '未连接',
            mqttTopicCommand: app.globalData.mqttTopicCommand || '未连接',
            currentDevice: app.globalData.currentDeviceId || '',
            commMode: app.globalData.COMM_MODE || '--',
            deviceCount: (app.globalData.boundDevices || []).length
        });
    }
});
