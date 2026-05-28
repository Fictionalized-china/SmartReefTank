-- SmartReefTank 数据库建表 SQL
-- 适用于 PlanetScale MySQL

-- 设备表
CREATE TABLE IF NOT EXISTS devices (
    id BIGINT AUTO_INCREMENT PRIMARY KEY,
    device_id VARCHAR(32) NOT NULL UNIQUE,
    reg_code VARCHAR(10) DEFAULT '',
    online TINYINT DEFAULT 0,
    registered_at DATETIME NULL,
    created_at DATETIME DEFAULT CURRENT_TIMESTAMP,
    updated_at DATETIME DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP,
    INDEX idx_device_id (device_id),
    INDEX idx_registered (registered_at)
);

-- 传感器数据日志
CREATE TABLE IF NOT EXISTS data_log (
    id BIGINT AUTO_INCREMENT PRIMARY KEY,
    device_id VARCHAR(32) NOT NULL,
    temperature FLOAT NULL,
    ph FLOAT NULL,
    water_ok TINYINT NULL,
    light TINYINT NULL,
    heater TINYINT NULL,
    pump TINYINT NULL,
    timestamp DATETIME DEFAULT CURRENT_TIMESTAMP,
    INDEX idx_device_time (device_id, timestamp),
    INDEX idx_timestamp (timestamp)
);

-- 命令日志
CREATE TABLE IF NOT EXISTS cmd_log (
    id BIGINT AUTO_INCREMENT PRIMARY KEY,
    device_id VARCHAR(32) NOT NULL,
    command VARCHAR(255) NOT NULL,
    status VARCHAR(20) DEFAULT 'sent',
    created_at DATETIME DEFAULT CURRENT_TIMESTAMP,
    INDEX idx_device_id (device_id)
);
