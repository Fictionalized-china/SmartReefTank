# SmartReefTank 后端部署指南

## 部署到 Render.com (免费)

### 1. 创建 Render 账号
https://render.com → Sign Up (用 GitHub 账号)

### 2. 创建 PlanetScale 数据库
https://planetscale.com → 创建数据库 `smartreef`

### 3. 在 Render 创建 Web Service
- **Name**: smartreef-backend
- **Environment**: Node
- **Build Command**: `npm install`
- **Start Command**: `node server.js`
- **Free Instance**: 512MB / 750h

### 4. 设置环境变量
在 Render Dashboard → Environment:
```
MQTT_BROKER=mqtt://broker-cn.emqx.io:1883
MQTT_USERNAME=
MQTT_PASSWORD=
DB_HOST=<PlanetScale host>
DB_USER=<PlanetScale user>
DB_PASSWORD=<PlanetScale password>
DB_NAME=smartreef
DB_SSL=true
PORT=3000
```

### 5. 部署
Push 代码到 GitHub → Render 自动部署

### 6. 验证
访问 https://smartreef-backend.onrender.com → 看到 `{"status":"ok"}`
