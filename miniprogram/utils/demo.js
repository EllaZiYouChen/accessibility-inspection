// 离线演示数据层
// 用途：体验版 / 正式版没有可访问的公网 HTTPS 后端时，小程序仍能完整演示
// 数据保存在本机 Storage，反馈、状态流转、新提交的体检结果都会保留。
const STORAGE_KEY = 'a11y_demo_state_v2'; // v2：种子数据与识别结果带 comparison 字段

const KNOWLEDGE_SOURCE = 'GB 50763-2012《无障碍设计规范》及常用工程实践（演示版，请以最新正式规范为准）';

const RULES = [
  { id: 'R01', category: '坡道', name: '坡道坡度', observation: '观察坡道起点、终点与水平投影长度，估算高差与水平长度之比', standard: '坡道坡度不应大于1:12（高:水平）；困难地段不大于1:8并须设扶手', source: 'GB 50763-2012 3.4.4', metricKey: 'ramp_gradient', comparison: 'lte', threshold: 0.0833, unit: '高:水平', severity: 'high', suggestion: '按每升高1.00m配置不少于12.00m水平长度；条件受限时分坡段设置，每段高差≤0.75m、中间设≥1.50m×1.50m休息平台。', obstacleType: '坡道坡度超标' },
  { id: 'R02', category: '坡道', name: '坡道净宽', observation: '观察坡道两侧扶手或挡墙之间的可通行净宽', standard: '无障碍坡道净宽不应小于1.20m', source: 'GB 50763-2012 3.4.4', metricKey: 'ramp_width', comparison: 'gte', threshold: 1.20, unit: 'm', severity: 'medium', suggestion: '将坡道通行净宽拓宽至≥1.20m；两侧固定物不得侵入通行带。', obstacleType: '通行净宽不足' },
  { id: 'R03', category: '出入口', name: '门洞净宽', observation: '观察门扇完全开启后门框之间的净通行宽度', standard: '无障碍门洞净宽不应小于0.80m', source: 'GB 50763-2012 3.5.7', metricKey: 'door_clear_width', comparison: 'gte', threshold: 0.80, unit: 'm', severity: 'high', suggestion: '门洞净宽改造至≥0.80m；采用平移门或外开门，避免门槛占用净宽。', obstacleType: '通行净宽不足' },
  { id: 'R04', category: '出入口', name: '门槛高差', observation: '观察门口地面是否存在台阶、门槛及高差', standard: '门槛高度不应大于15mm，且应做坡化或平整处理', source: 'GB 50763-2012 3.5.7', metricKey: 'threshold_height', comparison: 'lte', threshold: 0.015, unit: 'm', severity: 'high', suggestion: '移除门槛或将高差控制在≤0.015m；无法移除时用1:12缓坡过渡，坡面做防滑处理。', obstacleType: '地面高差' },
  { id: 'R05', category: '通道', name: '轮椅回转直径', observation: '观察走廊尽头、电梯厅、卫生间门口是否有直径1.50m的无障碍圆形回转空间', standard: '轮椅回转直径不应小于1.50m', source: 'GB 50763-2012 3.2.4', metricKey: 'turning_diameter', comparison: 'gte', threshold: 1.50, unit: 'm', severity: 'high', suggestion: '清空并标记直径≥1.50m的轮椅回转区；不可摆放垃圾桶、展架、停用设备等。', obstacleType: '回转空间不足' },
  { id: 'R06', category: '通道', name: '通道净宽', observation: '观察通道两侧固定障碍物之间的最窄通行宽度', standard: '单人无障碍通道净宽不应小于1.20m', source: 'GB 50763-2012 3.2.4', metricKey: 'corridor_width', comparison: 'gte', threshold: 1.20, unit: 'm', severity: 'medium', suggestion: '保证通道净宽≥1.20m；将杂物、占用物移至专用存放区，必要时拓宽隔断。', obstacleType: '通行净宽不足' },
  { id: 'R07', category: '卫生间', name: '无障碍卫生间净宽', observation: '观察无障碍厕所单间的横向净尺寸', standard: '无障碍厕所单间净宽不应小于1.80m', source: 'GB 50763-2012 3.9.2', metricKey: 'restroom_clear_width', comparison: 'gte', threshold: 1.80, unit: 'm', severity: 'medium', suggestion: '单间净宽按≥1.80m设置；调整隔断位置或合并相邻普通厕位。', obstacleType: '卫生间尺度不足' },
  { id: 'R08', category: '卫生间', name: '无障碍卫生间净深', observation: '观察无障碍厕所单间的进深尺寸及轮椅进入后的操作空间', standard: '无障碍厕所单间净深不应小于1.40m', source: 'GB 50763-2012 3.9.2', metricKey: 'restroom_clear_depth', comparison: 'gte', threshold: 1.40, unit: 'm', severity: 'medium', suggestion: '单间净深按≥1.40m设置；洗手盆与坐便器间保留轮椅侧向转移空间。', obstacleType: '卫生间尺度不足' },
  { id: 'R09', category: '扶手', name: '坡道扶手高度', observation: '观察坡道双侧扶手的上层扶手面距地面高度', standard: '坡道扶手高度宜为0.85m～0.90m，应设双层扶手', source: 'GB 50763-2012 3.4.7', metricKey: 'handrail_height', comparison: 'gte', threshold: 0.85, unit: 'm', severity: 'low', suggestion: '将上层扶手调整至0.85m～0.90m，并增设0.65m下层扶手。', obstacleType: '扶手缺失或高度不当' },
  { id: 'R10', category: '垂直交通', name: '电梯轿厢净宽', observation: '观察无障碍电梯轿厢内净宽度', standard: '无障碍电梯轿厢净宽不应小于1.40m', source: 'GB 50763-2012 3.7.2', metricKey: 'elevator_width', comparison: 'gte', threshold: 1.40, unit: 'm', severity: 'medium', suggestion: '选用净宽≥1.40m的轿厢；轿厢内壁设0.90m高扶手与盲文按钮。', obstacleType: '垂直交通不便' },
  { id: 'R11', category: '通道', name: '通道被占用', observation: '观察通道、安全出口、轮椅回转区内是否存在杂物、车辆、垃圾箱等占用', standard: '无障碍通道与回转区应保持畅通，不应被物体占用', source: 'GB 50763-2012 3.2.4 / 管理要求', metricKey: 'passage_occupancy', comparison: 'lte', threshold: 0.10, unit: '占用比例', severity: 'high', suggestion: '立即清除占用物，划定禁放区并张贴标识；建立每日巡查机制。', obstacleType: '占用堵塞' },
  { id: 'R12', category: '坡道', name: '坡道休息平台', observation: '观察长坡道中段是否设置平台及其净尺寸', standard: '坡道高度超过0.75m时应设深度≥1.50m的休息平台', source: 'GB 50763-2012 3.4.4', metricKey: 'ramp_landing_depth', comparison: 'gte', threshold: 1.50, unit: 'm', severity: 'medium', suggestion: '在坡道每段高差≤0.75m处增设≥1.50m深休息平台，平台坡度≤1:20。', obstacleType: '坡道休息平台缺失' }
];

const OBSTACLES = [
  { id: 'O01', name: '通行净宽不足', domain: '通行类', definition: '门洞、通道、坡道等可通行净宽小于规范要求，导致轮椅、助行器无法通过或需侧身通过。', icon: '↔' },
  { id: 'O02', name: '地面高差', domain: '高差类', definition: '门槛、台阶、地面接缝形成超过15mm的高差且未做坡化处理，形成通行阻断或绊倒风险。', icon: '⬆' },
  { id: 'O03', name: '坡道坡度超标', domain: '坡面类', definition: '坡道高差与水平长度之比大于1:12，独立使用轮椅难以安全上行。', icon: '◢' },
  { id: 'O04', name: '回转空间不足', domain: '空间尺度类', definition: '走廊尽端、电梯厅或卫生间门口缺少直径1.50m的圆形回转空间，轮椅无法掉头。', icon: '◎' },
  { id: 'O05', name: '占用堵塞', domain: '占用类', definition: '杂物、垃圾箱、违规停放车辆、临时展架等占用无障碍通道或回转区，属可立即整改的管理类问题。', icon: '⚠' },
  { id: 'O06', name: '扶手缺失或高度不当', domain: '安全辅助类', definition: '坡道/台阶扶手缺失、仅单侧设置或高度不在0.85m～0.90m范围内。', icon: '∥' },
  { id: 'O07', name: '卫生间尺度不足', domain: '空间尺度类', definition: '无障碍卫生间单间净宽/净深低于1.80m×1.40m，轮椅无法进入或完成侧向转移。', icon: '▦' },
  { id: 'O08', name: '垂直交通不便', domain: '设施类', definition: '电梯轿厢尺寸、按钮高度或盲文标识不满足无障碍要求，影响轮椅用户垂直通行。', icon: '⇅' }
];

// 与 C++ MockVisionApi 一致的四组场景预设：[label, metricKey, value, unit, x, y, w, h, note]
const PRESETS = [
  [
    ['入口坡道', 'ramp_gradient', 0.118, '高:水平', 0.08, 0.30, 0.42, 0.55, '坡面较陡，目测高差与水平长度比约1:8.5'],
    ['入口门槛', 'threshold_height', 0.032, 'm', 0.40, 0.68, 0.18, 0.07, '门扇下方可见明显高差，未见坡化'],
    ['入口门洞', 'door_clear_width', 0.72, 'm', 0.31, 0.20, 0.26, 0.62, '门扇全开后净宽约720mm'],
    ['坡道两侧', 'ramp_width', 1.05, 'm', 0.10, 0.34, 0.38, 0.50, '两侧扶手之间净宽约1050mm'],
    ['坡道扶手', 'handrail_height', 0.78, 'm', 0.13, 0.28, 0.34, 0.10, '上层扶手偏低，仅见单层扶手'],
    ['入口回转区', 'turning_diameter', 1.42, 'm', 0.55, 0.48, 0.30, 0.30, '门后可用回转空间约1.42m']
  ],
  [
    ['无障碍厕位', 'restroom_clear_width', 1.62, 'm', 0.12, 0.18, 0.40, 0.58, '单间横向净宽约1620mm'],
    ['无障碍厕位', 'restroom_clear_depth', 1.30, 'm', 0.14, 0.20, 0.36, 0.56, '单间进深约1300mm，轮椅侧向转移受限'],
    ['卫生间门', 'door_clear_width', 0.75, 'm', 0.34, 0.15, 0.20, 0.66, '卫生间门净宽约750mm，向内开启'],
    ['门前空间', 'turning_diameter', 1.20, 'm', 0.48, 0.42, 0.34, 0.36, '门前可利用圆形空间直径约1.20m'],
    ['卫生间外通道', 'passage_occupancy', 0.22, '占用比例', 0.62, 0.55, 0.22, 0.25, '清洁工具与垃圾桶占用通道约22%'],
    ['洗手台区域', 'restroom_clear_width', 1.92, 'm', 0.52, 0.24, 0.30, 0.44, '洗手台侧操作空间较充足']
  ],
  [
    ['走廊最窄处', 'corridor_width', 0.98, 'm', 0.20, 0.25, 0.22, 0.60, '两侧隔断之间净宽约980mm'],
    ['堆放杂物', 'passage_occupancy', 0.38, '占用比例', 0.46, 0.48, 0.30, 0.32, '纸箱与清洁车占用通道约38%'],
    ['走廊尽端', 'turning_diameter', 1.30, 'm', 0.60, 0.20, 0.34, 0.52, '尽端回转空间直径约1.30m'],
    ['通道门槛', 'threshold_height', 0.028, 'm', 0.38, 0.70, 0.20, 0.08, '地面接缝处高差约28mm'],
    ['普通门洞', 'door_clear_width', 0.92, 'm', 0.74, 0.26, 0.18, 0.50, '该门洞净宽约920mm，符合要求'],
    ['侧向通道', 'corridor_width', 1.45, 'm', 0.10, 0.62, 0.28, 0.28, '该段通道净宽约1.45m']
  ],
  [
    ['主入口坡道', 'ramp_gradient', 0.095, '高:水平', 0.10, 0.36, 0.36, 0.48, '图上标注高差0.95m、水平10.00m'],
    ['中途休息平台', 'ramp_landing_depth', 1.10, 'm', 0.36, 0.44, 0.16, 0.28, '平台进深标注1.10m'],
    ['无障碍电梯', 'elevator_width', 1.30, 'm', 0.66, 0.24, 0.24, 0.48, '轿厢净宽标注1300mm'],
    ['公共走廊', 'corridor_width', 1.10, 'm', 0.28, 0.62, 0.40, 0.18, '走廊净宽标注1.10m'],
    ['无障碍卫生间', 'restroom_clear_width', 1.85, 'm', 0.72, 0.60, 0.22, 0.28, '单间净宽标注1850mm，符合要求'],
    ['电梯厅', 'turning_diameter', 1.55, 'm', 0.58, 0.60, 0.28, 0.30, '电梯厅回转直径标注1.55m']
  ]
];

const SEED = [
  ['入口坡道坡度不达标', '坡道', '坡道坡度超标', 'high', '市民服务中心 东门', '东城区东侧路1号', 0.118, 0.0833, '高:水平', '按1:12重新铺设坡道，每升高1m配置12m水平长度。', 'pending', 6, 0.0009, 0.0011, 'lte'],
  ['无障碍卫生间门宽不足', '卫生间', '通行净宽不足', 'high', '市民服务中心 一层无障碍卫生间', '东城区东侧路1号 一层东侧', 0.72, 0.80, 'm', '门洞净宽拓宽至≥0.80m，改为外开或平移门。', 'processing', 3, 0.0007, 0.0014, 'gte'],
  ['走廊被清洁车占用', '通道', '占用堵塞', 'high', '市民服务中心 二层走廊', '东城区东侧路1号 二层西侧', 0.38, 0.10, '占用比例', '立即移除占用物，设置禁放标识并纳入每日巡查。', 'pending', 9, 0.0011, 0.0008, 'lte'],
  ['电梯厅回转空间不足', '通道', '回转空间不足', 'medium', '市民服务中心 电梯厅', '东城区东侧路1号 一层中庭', 1.30, 1.50, 'm', '清空直径1.50m回转区，调整宣传展架位置。', 'resolved', 4, 0.0004, 0.0017, 'gte'],
  ['门槛高差未坡化', '出入口', '地面高差', 'high', '社区医院 门诊入口', '东城区社区卫生服务中心', 0.035, 0.015, 'm', '拆除门槛或做1:12缓坡，坡面做防滑处理。', 'pending', 5, -0.0009, -0.0012, 'lte'],
  ['坡道扶手高度偏低', '扶手', '扶手缺失或高度不当', 'low', '社区医院 无障碍坡道', '东城区社区卫生服务中心 西门', 0.78, 0.85, 'm', '上层扶手调至0.85m～0.90m，增设0.65m下层扶手。', 'pending', 1, -0.0011, -0.0009, 'gte']
];

function domainOf(name) {
  for (let i = 0; i < OBSTACLES.length; i++) {
    if (OBSTACLES[i].name === name) return OBSTACLES[i].domain;
  }
  return '其他';
}

function isoLocal() {
  const d = new Date();
  const p = n => (n < 10 ? '0' : '') + n;
  return d.getFullYear() + '-' + p(d.getMonth() + 1) + '-' + p(d.getDate()) +
    'T' + p(d.getHours()) + ':' + p(d.getMinutes()) + ':' + p(d.getSeconds());
}

function uid(prefix) {
  return prefix + '-' + Date.now().toString(36).toUpperCase() +
    '-' + Math.floor(Math.random() * 10000).toString(36).toUpperCase();
}

function seedIssues() {
  const baseLat = 39.9087;
  const baseLng = 116.3975;
  const created = isoLocal();
  return SEED.map((s, idx) => ({
    id: 'ISSUE-DEMO-' + (idx + 1),
    inspectionId: 'DEMO',
    category: s[1],
    obstacleType: s[2],
    obstacleDomain: domainOf(s[2]),
    severity: s[3],
    title: s[0],
    description: '现场巡查发现：' + s[0] + '。',
    measuredValue: s[6],
    unit: s[8],
    standardValue: s[7],
    comparison: s[14] || 'gte',
    standardText: '应符合无障碍规范要求',
    source: 'GB 50763-2012',
    suggestion: s[9],
    latitude: baseLat + s[12],
    longitude: baseLng + s[13],
    locationName: s[4],
    address: s[5],
    imageName: 'demo.jpg',
    status: s[10],
    reporter: '巡查员',
    confirmCount: s[11],
    createdAt: created,
    updatedAt: created,
    tags: [s[1]],
    feedbacks: [],
    box: { x: 0.2, y: 0.3, w: 0.4, h: 0.4 }
  }));
}

function defaultState() {
  return { issues: seedIssues(), inspections: [], inspectionCount: 0 };
}

function load() {
  try {
    const raw = wx.getStorageSync(STORAGE_KEY);
    if (raw && Array.isArray(raw.issues) && raw.issues.length) return raw;
  } catch (e) { /* 首次运行或存储不可用 */ }
  const state = defaultState();
  save(state);
  return state;
}

function save(state) {
  try { wx.setStorageSync(STORAGE_KEY, state); } catch (e) { /* 忽略存储异常 */ }
}

function reset() {
  const state = defaultState();
  save(state);
  return state;
}

function hashString(s) {
  let h = 0;
  for (let i = 0; i < s.length; i++) h = ((h << 5) - h + s.charCodeAt(i)) | 0;
  return Math.abs(h);
}

function presetIndexFor(sceneType, fileName, imageSize) {
  const s = String(sceneType || '').toLowerCase();
  if (s.indexOf('restroom') >= 0 || s.indexOf('卫生间') >= 0 || s.indexOf('厕所') >= 0) return 1;
  if (s.indexOf('ramp') >= 0 || s.indexOf('坡道') >= 0 || s.indexOf('入口') >= 0) return 0;
  if (s.indexOf('corridor') >= 0 || s.indexOf('通道') >= 0 || s.indexOf('走廊') >= 0) return 2;
  if (s.indexOf('floorplan') >= 0 || s.indexOf('平面') >= 0) return 3;
  return hashString(fileName + '|' + sceneType + '|' + imageSize) % 4;
}

function analyze(payload) {
  const state = load();
  const preset = PRESETS[presetIndexFor(payload.sceneType, payload.fileName, (payload.imageBase64 || '').length)];
  const ruleMap = {};
  RULES.forEach(r => { ruleMap[r.metricKey] = r; });
  const seen = {};
  const issues = [];
  let high = 0, medium = 0, low = 0;
  const created = isoLocal();
  const inspectionId = uid('INS');
  const loc = payload.location || {};
  const lat = loc.lat || 39.9087;
  const lng = loc.lng || 116.3975;
  const locationName = loc.name || '未标记地点';
  const address = loc.address || '';

  preset.forEach(d => {
    const label = d[0], metricKey = d[1], value = d[2], unit = d[3];
    const x = d[4], y = d[5], w = d[6], h = d[7], note = d[8];
    const rule = ruleMap[metricKey];
    if (!rule || seen[metricKey]) return;
    let violated = false;
    if (rule.comparison === 'lte') violated = value > rule.threshold + 1e-6;
    else if (rule.comparison === 'gte') violated = value < rule.threshold - 1e-6;
    if (!violated) return;
    seen[metricKey] = true;
    if (rule.severity === 'high') high++;
    else if (rule.severity === 'medium') medium++;
    else low++;
    issues.push({
      id: uid('ISSUE'),
      inspectionId: inspectionId,
      category: rule.category,
      obstacleType: rule.obstacleType,
      obstacleDomain: domainOf(rule.obstacleType),
      severity: rule.severity,
      title: rule.name + '不达标',
      description: note + '；对照要求：' + rule.standard + '。',
      measuredValue: value,
      unit: unit,
      standardValue: rule.threshold,
      comparison: rule.comparison,
      standardText: rule.standard,
      source: rule.source,
      suggestion: rule.suggestion,
      latitude: lat,
      longitude: lng,
      locationName: locationName,
      address: address,
      imageName: payload.fileName || 'demo.png',
      status: 'pending',
      reporter: payload.reporter || '匿名用户',
      confirmCount: 0,
      createdAt: created,
      updatedAt: created,
      tags: [rule.category, rule.id, domainOf(rule.obstacleType)],
      feedbacks: [],
      box: { x: x, y: y, w: w, h: h }
    });
  });

  const score = Math.max(10, 100 - (high * 14 + medium * 8 + low * 4));
  const summary = issues.length
    ? '本次共识别 6 处候选无障碍要素，发现 ' + issues.length + ' 项潜在隐患（高 ' + high + ' / 中 ' + medium + ' / 低 ' + low + '），综合评分 ' + score + ' 分。建议优先处理高风险项，并在现场复核尺寸。'
    : '本次共识别 6 处候选无障碍要素，未发现明显不达标项，综合评分 ' + score + ' 分。建议保持定期巡查。';
  const inspection = {
    id: inspectionId,
    reporter: payload.reporter || '匿名用户',
    sceneType: payload.sceneType || 'auto',
    fileName: payload.fileName || 'demo.png',
    imagePath: payload.localImagePath || '',
    latitude: lat,
    longitude: lng,
    locationName: locationName,
    address: address,
    createdAt: created,
    score: score,
    summary: summary,
    issues: issues
  };
  state.inspections.push(inspection);
  state.inspectionCount++;
  state.issues = issues.concat(state.issues);
  save(state);
  return inspection;
}

function statistics() {
  const state = load();
  const byStatus = { pending: 0, processing: 0, resolved: 0, ignored: 0 };
  const bySeverity = { high: 0, medium: 0, low: 0 };
  const byCategory = {}, byObstacle = {};
  let confirmTotal = 0;
  state.issues.forEach(i => {
    if (byStatus[i.status] === undefined) byStatus[i.status] = 0;
    byStatus[i.status]++;
    if (bySeverity[i.severity] !== undefined) bySeverity[i.severity]++;
    byCategory[i.category] = (byCategory[i.category] || 0) + 1;
    byObstacle[i.obstacleType] = (byObstacle[i.obstacleType] || 0) + 1;
    confirmTotal += i.confirmCount || 0;
  });
  return {
    ok: true,
    total: state.issues.length,
    pending: byStatus.pending || 0,
    processing: byStatus.processing || 0,
    resolved: byStatus.resolved || 0,
    confirmTotal: confirmTotal,
    inspections: state.inspectionCount,
    byStatus: byStatus,
    bySeverity: bySeverity,
    byCategory: byCategory,
    byObstacle: byObstacle
  };
}

function queryIssues(params) {
  const state = load();
  const p = params || {};
  let list = state.issues.slice();
  if (p.status) list = list.filter(i => i.status === p.status);
  if (p.category) list = list.filter(i => i.category === p.category);
  if (p.reporter) list = list.filter(i => i.reporter === p.reporter);
  if (p.keyword) {
    const k = String(p.keyword).toLowerCase();
    list = list.filter(i => (i.title + i.locationName + i.address + i.obstacleType).toLowerCase().indexOf(k) >= 0);
  }
  return { ok: true, issues: list, total: list.length };
}

function findIssue(id, state) {
  // 必须允许传入同一个 state：wx.getStorageSync 每次返回新的反序列化对象，
  // 若这里再次 load()，修改的 issue 与 save() 保存的 state 将是两个不同对象，
  // 导致反馈/状态在真机上提交成功但刷新后丢失。
  const s = state || load();
  if (!s || !Array.isArray(s.issues)) return null;
  for (let i = 0; i < s.issues.length; i++) {
    if (s.issues[i].id === id) return s.issues[i];
  }
  return null;
}

function handle(path, method, data) {
  const rawPath = String(path || '');
  const clean = rawPath.split('?')[0];
  // api.js 把筛选条件拼在 URL 查询串上（与后端一致），这里解析出来
  let queryData = data;
  const qIndex = rawPath.indexOf('?');
  if (qIndex >= 0) {
    queryData = queryData || {};
    rawPath.slice(qIndex + 1).split('&').forEach(pair => {
      if (!pair) return;
      const kv = pair.split('=');
      try { queryData[decodeURIComponent(kv[0])] = decodeURIComponent(kv[1] || ''); }
      catch (e) { /* 忽略非法编码 */ }
    });
  }
  if (clean === '/api/health') {
    return { ok: true, service: '无障碍设施体检（离线演示模式）', version: '1.0.0', visionMode: 'mock', time: isoLocal() };
  }
  if (clean === '/api/config') {
    return { ok: true, visionMode: 'mock', visionModel: 'demo-local', knowledgeCount: RULES.length, obstacleCount: OBSTACLES.length, offlineMode: true };
  }
  if (clean === '/api/knowledge') {
    return { total: RULES.length, source: KNOWLEDGE_SOURCE, rules: RULES };
  }
  if (clean === '/api/obstacles') return OBSTACLES;
  if (clean === '/api/statistics') return statistics();
  if (clean === '/api/issues') return queryIssues(queryData);

  let m = clean.match(/^\/api\/issues\/([^/]+)\/feedback$/);
  if (m && method === 'POST') {
    const state = load();
    // 用同一个 state 查找，确保修改与 save(state) 作用于同一对象（真机 Storage 语义）
    const issue = findIssue(decodeURIComponent(m[1]), state);
    if (!issue) { const e = new Error('问题不存在'); e.statusCode = 404; throw e; }
    const d = data || {};
    issue.feedbacks = issue.feedbacks || [];
    issue.feedbacks.push({
      id: uid('FB'), issueId: issue.id, user: d.user || '匿名用户',
      type: d.type || 'comment', content: d.content || '',
      images: Array.isArray(d.images) ? d.images.slice(0, 9) : [],
      createdAt: isoLocal()
    });
    if (d.type === 'confirm') issue.confirmCount = (issue.confirmCount || 0) + 1;
    issue.updatedAt = isoLocal();
    save(state);
    return { ok: true, issue: issue };
  }

  m = clean.match(/^\/api\/issues\/([^/]+)\/status$/);
  if (m && method === 'PATCH') {
    const state = load();
    const issue = findIssue(decodeURIComponent(m[1]), state);
    if (!issue) { const e = new Error('问题不存在'); e.statusCode = 404; throw e; }
    const d = data || {};
    if (d.status) issue.status = d.status;
    issue.feedbacks = issue.feedbacks || [];
    issue.feedbacks.push({
      id: uid('FB'), issueId: issue.id, user: d.handler || '工作人员',
      type: 'resolve', content: d.note || '状态更新：' + (d.status || ''), createdAt: isoLocal()
    });
    issue.updatedAt = isoLocal();
    save(state);
    return { ok: true, issue: issue };
  }

  m = clean.match(/^\/api\/issues\/([^/]+)$/);
  if (m && method === 'GET') {
    const issue = findIssue(decodeURIComponent(m[1]));
    if (!issue) { const e = new Error('问题不存在'); e.statusCode = 404; throw e; }
    return { ok: true, issue: issue };
  }

  if (clean === '/api/inspections' && method === 'POST') {
    const inspection = analyze(data || {});
    return { ok: true, inspection: inspection, vision: '【离线演示识别】无需密钥，内置规范库比对', visionMode: 'mock' };
  }

  if (clean === '/api/demo/reset' && method === 'POST') {
    reset();
    return { ok: true, message: '演示数据已重置' };
  }

  const e = new Error('离线模式不支持该接口：' + clean);
  e.statusCode = 404;
  throw e;
}

module.exports = { handle, reset, RULES, OBSTACLES, STORAGE_KEY };
