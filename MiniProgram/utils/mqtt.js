/**
 * MQTT 客户端 (微信小程序原生 WebSocket 实现)
 *
 * 不依赖任何 npm 包，纯原生。
 * MQTT 3.1.1 协议最小实现，兼容 EMQX 公共 Broker。
 */

class MqttClient {
    constructor() {
        this.socket = null;
        this.dataListeners = [];
        this.cmdListeners = [];
        this.statusListeners = [];
        this.registerListeners = [];
        this.connectListeners = [];
        this.connected = false;
        this._topics = {};
        this._msgId = 1;
        this._pingTimer = null;
        this._reconnectTimer = null;
        this._reconnectDelay = 1000;
        this._url = '';
        this._opts = {};
    }

    /* ========== 公开 API ========== */

    connect(host, port, topics, auth) {
        this._topics = topics;
        this._opts = { host, port, auth };
        this._url = `wss://${host}:${port}/mqtt`;

        console.log('[MQTT] 连接:', this._url);
        this._doConnect();
    }

    publish(topic, payload) {
        return this._publish(topic, payload);
    }

    publishCommand(cmdObj) {
        return this._publish(this._topics.command, JSON.stringify(cmdObj));
    }

    publishRegister(data) {
        return this._publish(this._topics.register, JSON.stringify(data));
    }

    onData(fn)     { this.dataListeners.push(fn); }
    onCommand(fn)  { this.cmdListeners.push(fn); }
    onStatus(fn)   { this.statusListeners.push(fn); }
    onRegister(fn) { this.registerListeners.push(fn); }
    onConnect(fn)  { this.connectListeners.push(fn); }

    disconnect() {
        this._stopPing();
        if (this._reconnectTimer) {
            clearTimeout(this._reconnectTimer);
            this._reconnectTimer = null;
        }
        if (this.socket) {
            try { this.socket.close(); } catch (e) {}
            this.socket = null;
        }
        this.connected = false;
    }

    isConnected() { return this.connected; }

    /* ========== 内部实现 ========== */

    _doConnect() {
        this.disconnect();

        this.socket = wx.connectSocket({
            url: this._url,
            tcpNoDelay: true,
            success: () => console.log('[MQTT] Socket 创建成功'),
            fail: (err) => console.error('[MQTT] Socket 创建失败:', err)
        });

        this.socket.onOpen(() => {
            console.log('[MQTT] WebSocket 已打开，发送 CONNECT');
            this._sendConnect();
        });

        this.socket.onMessage((res) => {
            this._handleMessage(res.data);
        });

        this.socket.onClose(() => {
            console.log('[MQTT] WebSocket 关闭');
            this._stopPing();
            this.connected = false;
            this._notifyConnect(false);
            // 退避重连: 1s → 2s → 4s → ... → 最大 30s
            const delay = Math.min((this._reconnectDelay || 1000) * 2, 30000);
            this._reconnectDelay = delay;
            console.log('[MQTT]', delay / 1000, '秒后重连');
            this._reconnectTimer = setTimeout(() => {
                if (!this.connected) this._doConnect();
            }, delay);
        });

        this.socket.onError((err) => {
            console.error('[MQTT] WebSocket 错误:', err);
        });
    }

    /* ---- MQTT CONNECT 报文 ---- */
    _sendConnect() {
        const clientId = 'smartreef_mp_' + Math.random().toString(16).slice(2, 10);
        const auth = this._opts.auth || {};

        // Variable header
        const varHeader = [];
        // Protocol Name: "MQTT"
        varHeader.push(0x00, 0x04, 0x4D, 0x51, 0x54, 0x54);
        // Protocol Level: 4 (3.1.1)
        varHeader.push(0x04);

        // Connect Flags
        let flags = 0x02; // Clean Session
        let payload = [];

        // Client ID
        const clientIdBytes = this._strToBytes(clientId);
        payload.push(...this._lenBytes(clientIdBytes.length), ...clientIdBytes);

        // Will Topic (空)
        // Will Message (空)

        // Username
        if (auth.username) {
            flags |= 0x80;
            const uBytes = this._strToBytes(auth.username);
            payload.push(...this._lenBytes(uBytes.length), ...uBytes);
        }
        // Password
        if (auth.password) {
            flags |= 0x40;
            const pBytes = this._strToBytes(auth.password);
            payload.push(...this._lenBytes(pBytes.length), ...pBytes);
        }

        varHeader.push(flags);
        // Keep Alive: 30s
        varHeader.push(0x00, 0x1E);

        this._sendPacket(0x10, varHeader, payload);
    }

    /* ---- MQTT SUBSCRIBE 报文 ---- */
    _sendSubscribe() {
        const topics = this._topics;
        const subs = [];
        if (topics.data)     subs.push(topics.data);
        if (topics.command)  subs.push(topics.command);
        if (topics.status)   subs.push(topics.status);
        if (topics.register) subs.push(topics.register);

        const msgId = this._nextMsgId();
        const varHeader = [(msgId >> 8) & 0xFF, msgId & 0xFF];
        const payload = [];

        subs.forEach(t => {
            const tBytes = this._strToBytes(t);
            payload.push(...this._lenBytes(tBytes.length), ...tBytes);
            payload.push(0x01); // QoS 1
        });

        this._sendPacket(0x82, varHeader, payload);
        console.log('[MQTT] SUBSCRIBE 已发送');
    }

    /* ---- MQTT PUBLISH 报文 ---- */
    _publish(topic, message) {
        if (!this.socket || !this.connected || !topic) {
            console.warn('[MQTT] 未连接，无法发布');
            return false;
        }

        const tBytes = this._strToBytes(topic);
        const mBytes = this._strToBytes(message);

        const varHeader = [];
        varHeader.push(...this._lenBytes(tBytes.length), ...tBytes);
        // 不需要 Packet Identifier (QoS 0)

        const payload = mBytes;
        const fixedHeader = 0x30; // PUBLISH, QoS 0, no retain

        const remainingLength = varHeader.length + payload.length;
        const packet = [fixedHeader, ...this._encodeLength(remainingLength), ...varHeader, ...payload];

        this.socket.send({ data: new Uint8Array(packet).buffer });
        console.log('[MQTT] >>', topic, message);
        return true;
    }

    /* ---- MQTT PINGREQ ---- */
    _sendPing() {
        if (this.socket && this.connected) {
            this.socket.send({ data: new Uint8Array([0xC0, 0x00]).buffer });
        }
    }

    _startPing() {
        this._stopPing();
        this._pingTimer = setInterval(() => this._sendPing(), 25000);
    }

    _stopPing() {
        if (this._pingTimer) {
            clearInterval(this._pingTimer);
            this._pingTimer = null;
        }
    }

    /* ---- 消息处理 ---- */
    _handleMessage(raw) {
        // 优先二进制 ArrayBuffer, 兜底字符串 (带 &0xFF 掩码防截断)
        let bytes;
        if (raw instanceof ArrayBuffer) {
            bytes = new Uint8Array(raw);
        } else if (typeof raw === 'object' && raw.byteLength !== undefined) {
            bytes = new Uint8Array(raw);
        } else if (typeof raw === 'string') {
            const buf = new ArrayBuffer(raw.length);
            const view = new Uint8Array(buf);
            for (let i = 0; i < raw.length; i++) {
                view[i] = raw.charCodeAt(i) & 0xFF;
            }
            bytes = view;
        } else {
            return;
        }

        // 循环解析: 一帧可能包含多个 MQTT 报文
        let offset = 0;
        while (offset + 2 <= bytes.length) {
            const type = bytes[offset] & 0xF0;
            if (type < 0x10) break;

            offset++;
            let remLen = 0, mul = 1, lenBytes = 0;
            while (offset < bytes.length && lenBytes < 4) {
                remLen += (bytes[offset] & 0x7F) * mul;
                lenBytes++;
                if ((bytes[offset] & 0x80) === 0) break;
                mul *= 128;
                offset++;
            }
            offset++;

            const pktEnd = offset + remLen;
            if (pktEnd > bytes.length) break;

            switch (type) {
                case 0x20: // CONNACK
                    this._handleConnack(bytes, offset);
                    break;

                case 0x30: { // PUBLISH
                    const tLen = (bytes[offset] << 8) | bytes[offset + 1];
                    const topic = this._bytesToStr(bytes.slice(offset + 2, offset + 2 + tLen));
                    const payload = this._bytesToStr(bytes.slice(offset + 2 + tLen, pktEnd));

                    console.log('[MQTT] <<', topic, payload);

                    try {
                        const data = JSON.parse(payload);
                        data._topic = topic;

                        const matchTopic = (pattern) => {
                            if (!pattern) return false;
                            if (topic === pattern) return true;
                            const re = new RegExp(
                                '^' + pattern.replace(/\+/g, '[^/]+').replace(/\//g, '\\/') + '$'
                            );
                            return re.test(topic);
                        };

                        if (matchTopic(this._topics.data))
                            this.dataListeners.forEach(fn => fn(data));
                        else if (matchTopic(this._topics.command))
                            this.cmdListeners.forEach(fn => fn(data));
                        else if (matchTopic(this._topics.status))
                            this.statusListeners.forEach(fn => fn(data));
                        else if (matchTopic(this._topics.register))
                            this.registerListeners.forEach(fn => fn(data));
                    } catch (e) {
                        console.error('[MQTT] 解析错误:', e, 'raw:', payload);
                    }
                    break;
                }

                case 0x90: // SUBACK
                    console.log('[MQTT] SUBACK');
                    break;

                case 0xD0: // PINGRESP
                    break;

                default:
                    console.log('[MQTT] 未知报文:', type.toString(16));
            }

            offset = pktEnd;
        }
    }

    _handleConnack(bytes, pos) {
        if (bytes[pos] === 0x00) {
            console.log('[MQTT] CONNACK 成功!');
            this.connected = true;
            this._reconnectDelay = 1000; // 重置退避
            this._notifyConnect(true);
            this._startPing();
            // 连接成功后订阅
            this._sendSubscribe();
        } else {
            console.error('[MQTT] CONNACK 失败, 返回码:', bytes[pos]);
        }
    }

    /* ---- 工具方法 ---- */

    _sendPacket(fixedHeader, varHeader, payload) {
        const remaining = varHeader.length + payload.length;
        const packet = [fixedHeader, ...this._encodeLength(remaining), ...varHeader, ...payload];
        this.socket.send({ data: new Uint8Array(packet).buffer });
    }

    _nextMsgId() {
        this._msgId = (this._msgId + 1) & 0xFFFF;
        return this._msgId;
    }

    _notifyConnect(status) {
        this.connectListeners.forEach(fn => fn(status));
    }

    /* ---- 字节工具 ---- */

    _lenBytes(len) {
        return [(len >> 8) & 0xFF, len & 0xFF];
    }

    _encodeLength(len) {
        const result = [];
        do {
            let d = len % 128;
            len = Math.floor(len / 128);
            if (len > 0) d |= 0x80;
            result.push(d);
        } while (len > 0);
        return result;
    }

    _strToBytes(str) {
        const bytes = [];
        for (let i = 0; i < str.length; i++) {
            const c = str.charCodeAt(i);
            if (c < 0x80) {
                bytes.push(c);
            } else if (c < 0x800) {
                bytes.push(0xC0 | (c >> 6), 0x80 | (c & 0x3F));
            } else {
                bytes.push(0xE0 | (c >> 12), 0x80 | ((c >> 6) & 0x3F), 0x80 | (c & 0x3F));
            }
        }
        return bytes;
    }

    _bytesToStr(bytes) {
        let str = '';
        let i = 0;
        while (i < bytes.length) {
            const c = bytes[i];
            if (c < 0x80) {
                str += String.fromCharCode(c);
                i++;
            } else if (c < 0xE0) {
                str += String.fromCharCode(((c & 0x1F) << 6) | (bytes[i + 1] & 0x3F));
                i += 2;
            } else {
                str += String.fromCharCode(((c & 0x0F) << 12) | ((bytes[i + 1] & 0x3F) << 6) | (bytes[i + 2] & 0x3F));
                i += 3;
            }
        }
        return str;
    }
}

module.exports = new MqttClient();
