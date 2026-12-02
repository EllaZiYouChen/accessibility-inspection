# C++ 后端 API 说明

Base URL：`http://127.0.0.1:8080`（端口可在 `backend/data/config.json` 修改）。

所有响应均为 JSON（图片接口除外），并带 CORS 头。`ok` 表示业务是否成功。

> 小程序端内置了与这些接口一一对应的**离线演示实现**（`miniprogram/utils/demo.js`），默认开启；老师扫码体验版时无需后端即可跑通全流程。`app.js` 中 `globalData.offlineMode` 改为 `false` 即走本文件描述的真实 HTTP 接口。

---

## GET /api/health

健康检查。

```json
{ "ok": true, "service": "无障碍设施体检 C++ 后端", "version": "1.0.0", "visionMode": "mock", "time": "..." }
```

## GET /api/config

返回当前识别模式与知识库/障碍物条目数量。

## GET /api/knowledge

返回规范知识库。

```json
{
  "total": 12,
  "source": "GB 50763-2012 ...",
  "rules": [
    {
      "id": "R01", "category": "坡道", "name": "坡道坡度",
      "observation": "...", "standard": "坡度不应大于1:12",
      "source": "GB 50763-2012 3.4.4",
      "metricKey": "ramp_gradient", "comparison": "lte", "threshold": 0.0833,
      "unit": "高:水平", "severity": "high", "suggestion": "...", "obstacleType": "坡道坡度超标"
    }
  ]
}
```

## GET /api/obstacles

返回 8 类障碍物的归类、界定标准与编码。

## POST /api/inspections

提交图片并体检（核心接口）。请求体：

```json
{
  "imageBase64": "iVBORw0KGgo...（标准 Base64）",
  "fileName": "photo.jpg",
  "sceneType": "ramp | restroom | corridor | floorplan | auto",
  "reporter": "居民小林",
  "location": {
    "lat": 39.9087,
    "lng": 116.3975,
    "name": "市民服务中心东门",
    "address": "东城区东侧路1号"
  }
}
```

响应：

```json
{
  "ok": true,
  "visionMode": "mock",
  "vision": "【模拟视觉大模型输出】...",
  "inspection": {
    "id": "INS_...",
    "score": 32,
    "summary": "发现 6 项潜在隐患（高 4 / 中 1 / 低 1）...",
    "locationName": "市民服务中心东门",
    "imagePath": "/api/image?name=INS_..._photo.jpg",
    "issues": [
      {
        "id": "ISSUE_...", "title": "坡道坡度不达标", "category": "坡道",
        "obstacleType": "坡道坡度超标", "obstacleDomain": "坡面类",
        "severity": "high", "measuredValue": 0.118, "unit": "高:水平",
        "standardValue": 0.0833, "standardText": "...", "source": "GB 50763-2012 3.4.4",
        "suggestion": "按每升高1.00m配置不少于12.00m水平长度...",
        "latitude": 39.9087, "longitude": 116.3975,
        "status": "pending", "confirmCount": 0,
        "box": { "x": 0.08, "y": 0.30, "w": 0.42, "h": 0.55 }
      }
    ]
  }
}
```

> 图片大小上限约 48 MB（Base64 后约 64 MB），足够小程序照片使用。

## GET /api/issues

查询问题列表，支持筛选与附近查询。

| 参数 | 说明 |
|---|---|
| `status` | `pending` / `processing` / `resolved` / `ignored` |
| `category` | 规范分类或障碍物归类名称 |
| `keyword` | 标题、描述、地点模糊匹配 |
| `lat` / `lng` / `radius` | 中心点与半径（公里）；传 `radius` 时按距离过滤 |
| `reporter` | 按上报人筛选（我的上报） |

响应：

```json
{ "ok": true, "total": 6, "issues": [ /* Issue 对象数组 */ ] }
```

## GET /api/issues/{id}

获取单个问题详情（含 feedbacks 列表）。

## POST /api/issues/{id}/feedback

提交反馈（可附带现场图片）。

```json
{
  "user": "居民小林",
  "type": "confirm | comment",
  "content": "通道被清洁车挡住",
  "images": ["wxfile://usr/feedback/fb_xxx.png"]
}
```

- `images`：可选，最多 9 张。小程序端拍照/选图后保存到本地永久目录，只传路径，不会把图片二进制写进 JSON。
- 反馈列表（含单问题详情与 `GET /api/issues/{id}`）会在每条 feedback 中返回 `images` 数组，点击可放大预览。
- `type=confirm` 会同时增加问题的 `confirmCount`。工作人员状态变更也会写入一条 `resolve` 类型反馈。

## PATCH /api/issues/{id}/status

更新工单状态（工作人员）。

```json
{ "status": "processing", "handler": "张维修", "note": "已派单" }
```

## GET /api/statistics

平台统计。

```json
{
  "ok": true, "total": 6, "pending": 4, "processing": 1, "resolved": 1,
  "confirmTotal": 28, "inspections": 1,
  "byStatus": {...}, "bySeverity": {...}, "byCategory": {...}, "byObstacle": {...}
}
```

## GET /api/image?name=xxx

读取 `backend/data/uploads/` 中的图片。仅允许文件名，禁止路径穿越。

## POST /api/demo/seed

初始化/补充演示问题数据（已存在时不会重复写入）。

---

## 接入真实视觉大模型

修改 `backend/data/config.json`：

```json
{
  "vision": {
    "mode": "http",
    "endpoint": "http://127.0.0.1:9000/v1/vision",
    "apiKey": "your-key",
    "model": "your-vision-model"
  }
}
```

请求体格式：

```json
{
  "model": "...",
  "image": "<base64>",
  "prompt": "{\"task\":...,\"rules\":[...]}",
  "temperature": 0.2
}
```

期望响应：

```json
{
  "text": "模型文字说明",
  "detections": [
    {
      "label": "入口坡道",
      "metricKey": "ramp_gradient",
      "measuredValue": 0.12,
      "unit": "高:水平",
      "confidence": 0.93,
      "note": "目测坡度约1:8.3",
      "box": { "x": 0.1, "y": 0.3, "w": 0.4, "h": 0.5 }
    }
  ]
}
```

`metricKey` 必须能在知识库中找到（见 `/api/knowledge`），否则该条识别结果不会被转换为隐患。当前构建只支持 `http://` endpoint，HTTPS 请通过本地反向代理转发。
