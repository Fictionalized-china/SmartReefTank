/**
 * SmartReefTank 后端服务
 *
 * 功能:
 *   1. MQTT 桥接: 连接 EMQX Cloud，订阅所有设备数据
 *   2. 数据持久化: 写入 PlanetScale MySQL
 *   3. REST API: 设备管理、命令下发、历史查询 (Phase B 备案后启用)
 *
 * 部署: Render.com (免费) / 任何 Node.js 环境
 */

const express = require('express');
const cors = require('cors');
const mqtt = require('mqtt');
const mysql = require('mysql2/promise');
require('dotenv').config();

const app = express();
app.use(cors());
app.use(express.json());

/* ================================================================
 * 数据库连接池
 * ================================================================ */
let pool = null;

async function initDB() {
    if (!process.env.DB_HOST) {
        console.log('[DB] 数据库未配置，跳过');
        return;
    }
    try {
        pool = mysql.createPool({
            host: process.env.DB_HOST,
            user: process.env.DB_USER,
            password: process.env.DB_PASSWORD,
            database: process.env.DB_NAME,
            ssl: process.env.DB_SSL === 'true' ? { rejectUnauthorized: true } : undefined,
            waitForConnections: true,
            connectionLimit: 5
        });
        await pool.query('SELECT 1');
        console.log('[DB] PlanetScale MySQL 已连接');
    } catch (err) {
        console.error('[DB] 连接失败:', err.message);
        pool = null;
    }
}

/* ================================================================
 * MQTT 桥接
 * ================================================================ */
let mqttClient = null;

function initMQTT() {
    if (!process.env.MQTT_BROKER) {
        console.log('[MQTT] Broker 未配置，跳过');
        return;
    }

    mqttClient = mqtt.connect(process.env.MQTT_BROKER, {
        clientId: 'smartreef_server_' + Math.random().toString(16).slice(2, 8),
        username: process.env.MQTT_USERNAME || '',
        password: process.env.MQTT_PASSWORD || '',
        clean: true,
        reconnectPeriod: 5000
    });

    mqttClient.on('connect', () => {
        console.log('[MQTT] 已连接 EMQX Cloud');
        /* 订阅所有设备数据 */
        mqttClient.subscribe('smartreef/+/data', { qos: 1 }, (err) => {
            if (!err) console.log('[MQTT] 已订阅: smartreef/+/data');
        });
        mqttClient.subscribe('smartreef/+/status', { qos: 1 }, (err) => {
            if (!err) console.log('[MQTT] 已订阅: smartreef/+/status');
        });
    });

    mqttClient.on('message', async (topic, payload) => {
        try {
            const data = JSON.parse(payload.toString());
            /* 提取 device_id: smartreef/{device_id}/data */
            const parts = topic.split('/');
            const deviceId = parts[1] || 'unknown';

            console.log(`[MQTT] ${deviceId} →`, JSON.stringify(data));

            /* 写入数据库 */
            if (pool && topic.endsWith('/data')) {
                await pool.query(
                    `INSERT INTO data_log (device_id, temperature, ph, water_ok, light, heater, pump)
                     VALUES (?, ?, ?, ?, ?, ?, ?)`,
                    [deviceId, data.t, data.ph, data.w, data.l, data.h, data.p]
                ).catch(() => {});  /* 忽略写入失败 */
            }

            if (pool && topic.endsWith('/status')) {
                await pool.query(
                    `INSERT INTO devices (device_id, reg_code, online)
                     VALUES (?, ?, ?)
                     ON DUPLICATE KEY UPDATE online=?, reg_code=COALESCE(NULLIF(?, ''), reg_code)`,
                    [deviceId, data.reg_code || '', data.online ? 1 : 0,
                     data.online ? 1 : 0, data.reg_code || '']
                ).catch(() => {});
            }
        } catch (e) {
            /* 忽略解析错误 */
        }
    });

    mqttClient.on('error', (err) => {
        console.error('[MQTT] 错误:', err);
    });
}

/* ================================================================
 * REST API (Phase B 备案后启用)
 * ================================================================ */

/* 健康检查 */
app.get('/', (req, res) => {
    res.json({ service: 'SmartReefTank Backend', version: '1.0.0', status: 'ok' });
});

/* 微信登录 */
app.post('/api/login', async (req, res) => {
    /* TODO: 调用微信 code2session 获取 openid */
    res.json({ token: 'dev_token', user: { id: 1, nickname: '测试用户' } });
});

/* 设备配对 */
app.post('/api/bind', async (req, res) => {
    const { device_id, reg_code } = req.body;
    if (!device_id || !reg_code) {
        return res.status(400).json({ error: '缺少 device_id 或 reg_code' });
    }
    /* TODO: 验证注册码 */
    if (pool) {
        await pool.query(
            `UPDATE devices SET registered_at = NOW() WHERE device_id = ? AND reg_code = ?`,
            [device_id, reg_code]
        );
    }
    res.json({ ok: true, device_id });
});

/* 获取已绑定设备 */
app.get('/api/devices', async (req, res) => {
    if (!pool) return res.json({ devices: [] });
    const [rows] = await pool.query(
        `SELECT device_id, reg_code, online, registered_at FROM devices WHERE registered_at IS NOT NULL`
    );
    res.json({ devices: rows });
});

/* 下发命令 (通过 MQTT) */
app.post('/api/command', async (req, res) => {
    const { device_id, cmd } = req.body;
    if (!device_id || !cmd) {
        return res.status(400).json({ error: '缺少 device_id 或 cmd' });
    }
    const topic = `smartreef/${device_id}/command`;
    if (mqttClient) {
        mqttClient.publish(topic, JSON.stringify(cmd), { qos: 1 });
        console.log(`[API] 命令已发送: ${topic} →`, cmd);
        res.json({ ok: true });
    } else {
        res.status(503).json({ error: 'MQTT 未连接' });
    }
});

/* 获取设备最新数据 */
app.get('/api/data/:device_id', async (req, res) => {
    if (!pool) return res.json({});
    const [rows] = await pool.query(
        `SELECT * FROM data_log WHERE device_id = ? ORDER BY timestamp DESC LIMIT 1`,
        [req.params.device_id]
    );
    res.json(rows[0] || {});
});

/* 获取历史数据 */
app.get('/api/history/:device_id', async (req, res) => {
    if (!pool) return res.json({ data: [] });
    const hours = parseInt(req.query.hours) || 24;
    const [rows] = await pool.query(
        `SELECT * FROM data_log WHERE device_id = ? AND timestamp > DATE_SUB(NOW(), INTERVAL ? HOUR) ORDER BY timestamp ASC`,
        [req.params.device_id, hours]
    );
    res.json({ data: rows });
});

/* ================================================================
 * 启动
 * ================================================================ */
const PORT = process.env.PORT || 3000;

async function start() {
    await initDB();
    initMQTT();
    app.listen(PORT, () => {
        console.log(`[Server] SmartReefTank 后端已启动: http://localhost:${PORT}`);
    });
}

start();
