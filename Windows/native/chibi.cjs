// Draw at the character's feet. Arms, feet, hair and accessories have separate pivots.
const {Path2D} = require('@napi-rs/canvas');
const styles = {
    mika: ['#ff98b1','#c44b79','#ffe0db','#bb3663','#6f3158'],
    sora: ['#76dfda','#2788ab','#c7fcf4','#226fa2','#215976'],
    rin:  ['#b398ed','#644691','#ebd9ff','#693f91','#543a77'],
    reo:  ['#d96342','#823347','#ffcb73','#c54627','#37465a'],
    kai:  ['#35415d','#21203e','#61e5e4','#308dad','#28455b'],
    aki:  ['#91b86a','#46756b','#fff5a4','#417956','#385343']
};
module.exports = function draw(g, who, action, yaw, t) {
    const [hair, shade, light, iris, dress] = styles[who];
    const ink='#30233f', skin='#ffe4d1', gold='#ffce65', white='#fff9ec';
    const cat=who==='mika', mage=who==='rin';
    const caster=['reo','kai','aki'].includes(who);
    const a=t*Math.PI*2, swing=Math.sin(a), bounce=Math.abs(swing);
    const moving=['run','walk'].includes(action), sleep=action==='sleep';
    const attack=action.startsWith('paw')||action==='stretch';
    const wave=attack?Math.sin(t*Math.PI):0;
    const crouch=sleep?1:action==='lieDown'?t:action==='wake'?1-t:action==='sit'?.45:0;
    const spin=['spinFall','roll','purr360'].includes(action);
    const shape=(p,fill,stroke=ink,width=1.55)=>{
        if(fill){g.fillStyle=fill; g.fill(p)}
        if(stroke){g.strokeStyle=stroke;g.lineWidth=width;g.stroke(p)}
    };
    const path=(d,...colors)=>shape(new Path2D(d),...colors);
    function oval(x,y,w,h,...colors){
        const p=new Path2D();p.ellipse(x,y,w,h,0,0,Math.PI*2);shape(p,...colors);
    }
    function star(x,y,r){
        g.save();g.translate(x,y);g.scale(r,r);
        path('M0 -1 L.28 -.26 1 0 .28 .26 0 1 -.28 .26 -1 0 -.28 -.26Z',gold,ink,.13);
        g.restore();
    }
    const pair=fn=>{for(const s of [-1,1]){g.save();g.scale(s,1);fn(s);g.restore()}};
    g.lineCap=g.lineJoin='round';
    oval(0,0,17,3,'#39244636',null);
    g.translate(0,-30+12*crouch-(moving?bounce*4:wave*6));
    if(spin) g.rotate(a);
    g.rotate(moving?.12*Math.sin(yaw):.035*swing);
    g.scale(Math.sin(yaw)<0?-1:1,1);
    // Hair behind the shoulders and trailing ribbons.
    if(mage)path('M-19 -14 Q-26 8 -29 16 Q-8 22 0 14 Q13 21 29 16 Q23 9 19 -14Z',shade);
    pair(s=>{
        if(who==='sora'){
            g.save();
            g.translate(18,-17);g.rotate(-.28+.19*Math.sin(a+s*.45));
            path('M0 0 C16 -6 9 20 15 27 Q-1 25 0 0Z',hair);
            path('M4 7 Q7 18 12 24 Q4 22 4 7',shade,null);
            oval(3,0,4,5,gold);
            g.restore();
        }
        g.translate(5,16);
        g.rotate(crouch*-1.2+(moving?s*swing*.83:0));
        path('M-3 0 L3 0 3 10 -3 10Z',caster?shade:white);
        oval(1,10,4.8,3.2,dress);
    });
    if(caster){
        path('M-10 0 L10 0 11 19 0 17 -11 19Z',dress);
        path('M-9 2 L2 9 2 17 M-9 14 H-3',null,light,1.5);
        g.save();g.translate(-7,4);g.rotate(.22*swing);
        path('M0 0 Q-8 1 -22 -5 L-19 0 -24 3 Q-12 9 0 5Z',light);g.restore();
        oval(0,4,12,3,light);
    }else{
        path('M-9 1 Q-9 11 -15 17 Q0 24 15 17 Q9 10 9 1Z',dress);
        path('M-12 14 Q0 19 12 14',null,light,2);
        path('M-9 2 L0 12 9 2',white);
    }
    pair(s=>{
        g.translate(9,6);
        g.rotate(-.35-(moving?s*swing*.8:0)-(s===1||action==='pawBoth'?wave*2.35:0));
        oval(0,8,3.3,4,skin);
        path('M-3 -1 Q1 -4 4 0 L5 7 -4 7Z',dress);
        path('M-3 6 L4 6',null,light,1.6);
    });
    star(0,9,4);
    g.translate(0,-10+2*crouch+.9*swing);g.rotate(.045*swing+.17*crouch);
    oval(0,-3,22,20,hair);
    pair(()=>{
        if(cat){
            path('M7 -18 Q14 -27 20 -28 L22 -6Z',hair);
            path('M12 -18 L18 -24 19 -13Z',shade,null);
        }
        if(!caster)path('M15 -11 Q25 0 22 13 L17 10 14 14 12 3Z',shade);
    });
    oval(0,0,19,15,skin);
    g.save();g.translate(2*Math.abs(Math.sin(yaw)),0);
    pair(()=>{
        oval(12,7,3.4,1.65,'#ff9b98',null);
        if(sleep || (!moving && t>.85 && t<.95)){
            path('M4 3 Q8 6 12 3',null,ink,1.9);
        }else{
            oval(8,2.2,3.55,5.35,ink,null);
            oval(8,3.4,2.7,3.55,iris,null);
            oval(7,0,1.55,1.55,'white',null);
            oval(9,5,1,1,light,null);
            path('M5 -1 Q8 -4 12 -2 L13 -3',null,ink,1.4);
        }
    });
    if(wave>.4)oval(0,8,2,1.8,'#ee718b');
    else path('M-2 8 Q0 10 2 8',null,ink,1.15);
    g.restore();
    path('M-21 -4 Q-20 -23 0 -22 Q21 -22 21 -2 L18 7 Q14 -2 7 -8 L9 -3 Q1 -4 -3 -12 Q-4 -5 -12 -2 L-11 -7 Q-16 -4 -18 7Z',hair);
    path('M-14 -13 Q-10 -17 -5 -17 M-1 -18 L2 -18',null,light,2.7);
    if(caster){
        if(who==='reo'){
            path('M-21 -8 L-26 -17 -17 -15 -20 -24 -8 -20 -5 -30 2 -23 15 -28 13 -21 24 -21 19 -10 Q8 -15 0 -9 L-3 -15 -9 -10Z',hair);
            path('M-9 -19 L-3 -15 -4 -23 2 -17',null,light,2);
            path('M12 5 L15 3 M13 8 L16 6',null,shade,1.4);
        }else if(who==='kai'){
            pair(()=>{
                oval(20,0,4,7,dress);oval(21,0,2,4,light,null);
            });
            path('M-20 -7 Q0 -35 20 -9',null,light,2);
            path('M7 -15 L14 -8 M11 -15 L16 -10',null,light,1.6);
        }else{
            pair(()=>oval(8,2.5,7,6.5,'#ffffff22',ink,1.2));
            path('M-1 2 H1',null,ink,1);
            path('M-3 -21 Q-16 -34 -20 -26 Q-14 -20 -3 -21 Q0 -34 11 -30 Q9 -23 -3 -21Z',hair);
        }
        g.save();g.translate(27+wave*4,6+3*swing);g.rotate(a);
        oval(0,0,6+wave*3,6+wave*3,light,shade,1);
        star(0,0,5+wave*3);g.restore();
    }else if(mage){
        path('M-19 -18 Q-14 -32 9 -35 L19 -17Z',dress);
        path('M-18 -20 Q0 -15 17 -21 L18 -16 -19 -14Z',gold);
        oval(0,-16,26,4,dress);star(12,-20,5);
    }else if(cat){
        path('M12 -10 L22 -15 21 -5 12 -10 6 -6 6 -15Z',dress);
        oval(13,-10,2.5,2.5,gold);
    }else{
        star(-14,-9,5);star(-9,-13,2.8);
        path('M-2 -22 Q-7 -31 5 -28 Q-2 -28 -2 -22',hair);
    }
    if(sleep){
        g.translate(25,-25-3*swing);
        path('M-3 -3 L3 -3 -3 3 3 3',null,ink,2.3);
    }
    if(wave>.3)star(28,-9,5*wave);
};
