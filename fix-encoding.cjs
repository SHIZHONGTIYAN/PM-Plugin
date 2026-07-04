const fs = require('fs');
let c = fs.readFileSync('C:/Users/Administrator/Desktop/PM-Plugin/PMPlugin.cpp', 'utf8');

// Fix 3 corrupted Chinese strings
// 1. "PM 总弹..." → "PM 总弹匣"
c = c.replace(/L"PM 总弹[^"]*; \}/g, 'L"PM 总弹匣"; }');
// 2. Label text → "总"  
c = c.replace(/GetItemLableText\(\) const override \{ return L"[^"]*; \}/g, 'GetItemLableText() const override { return L"总"; }');
// 3. Description → "QClaw 积分监控 — 显示弹匣余额百分比"
c = c.replace(/TMI_DESCRIPTION:\s+return L"QClaw [^"]*;/gm, 'TMI_DESCRIPTION:  return L"QClaw 积分监控 — 显示弹匣余额百分比";');

fs.writeFileSync('C:/Users/Administrator/Desktop/PM-Plugin/PMPlugin.cpp', c, 'utf8');

// Verify
c = fs.readFileSync('C:/Users/Administrator/Desktop/PM-Plugin/PMPlugin.cpp', 'utf8');
const lines = c.split('\n');
console.log('L37:', lines[36].trim());
console.log('L39:', lines[38].trim());
console.log('L270:', lines[269].trim());

// Also verify port change
const portLines = lines.filter(l => l.includes('28793') || l.includes('19800'));
console.log('Port lines:', portLines.map(l => l.trim()));
