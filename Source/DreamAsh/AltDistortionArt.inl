// Curved leading spars, two scallops and a forked tail on each familiar.
// The red membrane turns edge-on half a beat behind the wrist.
void StormBat(P p,float r,float a,float opacity)
{
    const Color black=Obsidian().Fade(opacity),red=Ruby.Fade(opacity),tip=Blush.Fade(opacity);
    const float flap=std::sin(a),bend=std::sin(a-.91f);
    for(float sign:{-1.f,1.f})
    {
        auto at=[&](float x,float y){ return p+P{sign*x*r,y*r}; };
        const P elbow=at(.44f,-.28f-.32f*flap);
        const P wing=at(1+.17f*bend,-.29f-.53f*flap-.29f*bend);
        const P claw=at(.49f,.27f-.21f*flap),spur=at(.07f,.27f);
        const P notch=at(.67f,-.07f-.39f*flap);
        const Color wine=Garnet.Fade(opacity);
        Edge(p,elbow,3,2,red,black);
        Edge(elbow,wing,2.3f,.84f,tip,red);
        Tri(p,elbow,spur,black,black,wine);
        Tri(elbow,at(.27f,.025f-.12f*flap),spur,black,wine,black);
        Tri(elbow,at(.27f,.025f-.12f*flap),claw,black,wine,red);
        Tri(elbow,claw,notch,black,red,wine);
        Tri(elbow,notch,wing,black,wine,red);
        Edge(elbow,claw,1.7f,.6f,black,tip);
        Edge(notch,wing,1,.4f,red,tip);
        Tri(at(0,.24f),at(.11f,0),at(.14f,-.28f),black,black,black);
        Gem(at(.059f,.018f),1.45f,-sign*.48f,tip,Ruby.Fade(opacity));
    }
    Gem(p+P{0,r*.23f},r*.32f,1.57f,black,Garnet.Fade(opacity));
}

// Draw the current back up the channel, from its foot toward the clouds.
// A stable silhouette on the first flash, then a narrower return stroke.
void StormBolt(P root,int index,float age)
{
    const unsigned seed=821+index*113;
    const float hot=Sq(1-Sat(age/9)), body=1-Ease((age-1)/9);
    const float size=(age<2?1.f:age<3?.63f:age<5?.82f:.44f)*body;
    const float lean=index==0?69.f:(Sample(seed)-.48f)*154.f;
    const bool echo=age>=3;
    if(size<.01f)return;
    Glow(root+P{0,-127},67*size,234,Ruby.Fade(.56f*body));
    P last=root;
    for(int i=1;i<=18;++i)
    {
        const float t=i/18.f;
        const float drift=lean*t+(Sample(seed+i)-.5f)*(62+58*t);
        const float ripple=echo?(Sample(seed+60+i)-.5f)*30:0;
        const P loc=root+P{drift+ripple,-t*690+(Sample(seed+25+i)-.5f)*36};
        const float width=(10+7*Sample(seed+39+i))*size*(1-.46f*t);
        if(i%3==2)
        {
            const float sign=(i%2 || index==0)?1.f:-1.f;
            // The bottom fork climbs away from the pavement.
            const float vertical=i==2?-1.f:1.f;
            const P elbow=last+P{sign*(37+44*Sample(seed+i+22)),42*vertical};
            const P tip=elbow+P{sign*(23+36*Sample(seed+i+31)),84*vertical};
            ArcFlash(last,elbow,34,4*size,Ruby.Fade(body),seed+i*21);
            ArcFlash(elbow,tip,40,2*size,Blush.Fade(body),seed+i*27);
            ArcFlash(elbow,elbow+P{-sign*17,48*vertical},23,1.5f*size,Orchid.Fade(body),seed+i);
        }
        const P a=last-(loc-last)*.043f;
        Edge(a,loc,width*3.1f,width*2.5f,Ruby.Fade(.31f*body),Ruby.Fade(.16f*body),true);
        Edge(a,loc,width*1.32f,width,Garnet.Fade(body),Ruby.Fade(body));
        Edge(a,loc,width,width*.72f,Ruby.Fade(body),Blush.Fade(body),true);
        Edge(a,loc,width*.56f,width*.28f,Pearl.Fade(body),Pearl.Fade(body));
        ArcFlash(last,loc,14,1.5f*size,Blush.Fade(body),seed+i*7);
        if(i%3==1)Glow(last,28*size,43*size,Blush.Fade(.52f*hot));
        last=loc;
    }
}

// The small contact arcs follow the hurt pose between the stationary bolts.
// Shorten their trailing ribbons when a corner leaves little room to slide.
void StormRide()
{
    const unsigned seed=71*cue.variant+int(f);
    const float a=1-Sat(f/6),length=34+cue.dx*2.1f;
    Glow({},52,73,Ruby.Fade(.35f*a));
    Flare({},42*a,-.44f,Blush,a);
    for(int j=0;j<3;++j)
    {
        const float y=(j-1)*38.f;
        const P head{13+8*std::sin(f+j),y};
        const P tail{-length*(.61f+.6f*Sample(seed+j)),y+22*std::cos(j+f)};
        Ribbon(tail,{-38,y-16},head,8*a,Garnet.Fade(0),Ruby.Fade(a));
        ArcFlash(head,tail,23,2.95f,Blush.Fade(.9f*a),seed+j*17);
    }
    for(float side:{-1.f,1.f})
        ArcFlash({side*23,-64},{side*35,61},48,2.6f,Ruby.Fade(.77f),seed+int(4+side));
}

// Each seal ignites five frames before its bolt. The running seam joins
// neighboring seals, and the ember wake cools independently of the next hit.
void Bloodstorm()
{
    using namespace AshAlt::Storm;
    const float spacing=cue.dx;
    for(int i=0;i<Count;++i)
    {
        const float age=f-Strike(i);
        if(age<-Gap || age>=Tail)continue;
        const P root{spacing*i,cue.dy-3};
        const float wind=Sat(1+age/Gap),cool=Sat(age/Tail);
        const float rise=Out(cool),a=1-Ease(cool);
        const unsigned seed=311+233*i;
        const float r=Radius*(.35f+.65f*wind+.45f*rise);
        if(i && spacing>2)
        {
            const P prev=root-P{spacing,0};
            P q=prev;
            for(int j=1;j<=9;++j)
            {
                const P next=prev+P{spacing*wind*j/9.f,(Sample(seed+j)-.5f)*14};
                Edge(q,next,13*a,8*a,Garnet.Fade(a),Ruby.Fade(a*.66f));
                Edge(q,next,5,2,Blush.Fade(a),Ruby.Fade(a),true);
                if(j%2)Blade(q,q+P{-22,-(5+25*Sample(seed+j+6))},6*a,Garnet.Fade(a),Ruby.Fade(a));
                q=next;
            }
            Glow((prev+q)*.5f,spacing*.7f*wind,11,Ruby.Fade(.64f*a));
        }
        Glow(root,r*1.46f,r*.39f,Ruby.Fade(.58f*wind*a));
        Seal(root,r,r*.169f,age*.11f,Garnet.Fade(a),Blush.Fade(a),8);
        Orbit(root,r*.8f,r*.12f,-age*.32f,Turn,3.4f,Ruby.Fade(a));
        if(age<0)
        {
            for(float side:{-1.f,1.f})
            {
                const P from=root+P{side*r,-9};
                ArcFlash(from,root,23,1.85f,Ruby.Fade(wind),seed+int(f));
                Blade(from,from+P{side*15,-wind*36},6,Garnet,Blush);
            }
            const P jewel=root+P{0,-14-40*(1-wind)};
            Gem(jewel,12,-1.57f,Garnet,Blush);
            Flare(jewel,18*wind,-.09f,Blush,wind);
            continue;
        }
        const float burst=1-Sat(age/8);
        for(int j=-4;j<=4 && burst>0;++j)
        {
            const float reach=53+Sample(seed+j+37)*102;
            const P tip=root+P{j*23.f*(1.31f-.61f*burst),-reach*(1-.038f*j*j)*burst};
            const P stem=root+P{j*9.f,1};
            Blade(stem,tip,27*burst,Garnet.Fade(a),Ruby.Fade(a),.36f);
            Edge(stem,tip,4*burst,.23f,Blush.Fade(a),Ruby.Fade(a));
        }
        if(i==Count-1)
        {
            // The last strike opens upward like a pair of crimson wings.
            for(float side:{-1.f,1.f})
            {
                const P crown=root+P{side*(88+39*rise),-243-64*rise};
                Ribbon(root,root+P{side*8,-163},crown,30*a,Garnet.Fade(a),Blush.Fade(a));
                ArcFlash(root,crown,56,4.4f*a,Ruby.Fade(a),seed+int(9*side+age+20));
                for(int k=0;k<3;++k)
                {
                    const P claw=crown+P{side*k*19.f,41.f*k};
                    Blade(root+P{side*24,-35},claw,15*a,Garnet.Fade(0),Ruby.Fade(a));
                }
            }
        }
        StormBolt(root,i,age);
        Glow(root+P{0,-12},101,51,Ruby.Fade(burst));
        Flare(root+P{0,-12},97*burst,.03f,Blush,burst);
        for(int j=0;j<17;++j)
        {
            const float dx=(Sample(seed+71+j)-.5f)*256,dy=65+187*Sample(seed+97+j);
            const P p=root+P{dx*rise,78*cool*cool-dy*rise};
            Edge(p-P{dx,130*cool-dy}*(.19f*burst),p,.1f,2.7f,Ruby.Fade(0),Blush.Fade(a));
            Gem(p,(2+7*Sample(seed+131+j))*a,-1.57f+dx*.006f+cool,Pearl.Fade(a),Ruby.Fade(a));
        }
        if(age>=2)
        {
            const float v=Out((age-2)/16);
            const P bat=root+P{-32-(47+49*Sample(seed))*v,-38-(142+80*Sample(seed+31))*v};
            StormBat(bat,12+8*rise,age*.61f+i,a);
        }
    }
}

// Release accents stay where the caster put them, so a traveling shot never
// drags the caster's palm flash or the initial fractures across the stage.
void AltRelease(int who)
{
    const float u=Sat(f/17),a=Sq(1-u),t=Out(u);
    if(who==0)
    {
        const P palm=cue.dy>0?P{80,-108}:P{70,-9};
        const P foot{float(AshAlt::Storm::First),cue.dy-3};
        if(f<6)
        {
            const float pulse=1-Sat(f/6);
            ArcFlash(palm,foot,cue.dy>0?61:12,5*pulse,Ruby.Fade(pulse),651+int(f/2));
            Glow(palm,47,31,Ruby.Fade(pulse*.71f));
            Flare(palm,38*pulse,-.12f,Blush,pulse);
        }
        for(int j=0;j<3;++j)
        {
            const P q=Bezier(palm,palm+P{-76+67.f*j,-123},palm+P{28+51.f*j,-180+63.f*j},t);
            StormBat(q,12+7*Sample(j),j+f*.53f,1-u);
        }
    }
    else if(who==1)
    {
        const P palm{104,-163};
        for(int i=0;i<3;++i)
        {
            const float k=Sat(u*1.6f-i*.18f);
            Orbit(palm+P{110*k,0},9+25*k,17+95*k,.7f*i,Turn,5*(1-k),Ivory.Fade(1-k),.11f,32);
        }
        Flare(palm,88*a,.05f,Gold,a);
    }
    else if(who==2)
    {
        const P punch{28,-12};
        Glow(punch,169,49,Copper.Fade(a));
        for(float x:{-1.f,1.f})
        {
            const P fist=punch+P{18*x,0};
            Edge(fist+P{-21,-222},fist,1,18*a,Steel.Fade(0),Jade.Fade(a),true);
            Ribbon(fist+P{-31,-283},fist+P{54*x,-151},fist,27*a,Steel.Fade(0),Ice.Fade(a));
            Flare(fist,86,-.9f*x,Ice,a);
        }
        Gear(punch,46+103*t,8+17*t,f*.039f,20,Steel.Fade(a),Jade.Fade(a));
        for(int i=0;i<15;++i)
        {
            const P d{(Sample(i+16)-.54f)*264,-38-138*Sample(i)};
            const P q=punch+d*t+P{0,87*u*u};
            const P back=punch+d*Sat(t-.18f)+P{0,84*u*u};
            Edge(back,q,.25f,2.9f,Copper.Fade(0),Gold.Fade(1-u));
            Gem(q,(3+8*Sample(121+i))*(1-u),i*.8f+u*6,Steel.Fade(1-u),Copper.Fade(a));
        }
    }
    else if(who==3)
    {
        // A flick of the wrist pulls three silk lines taut before the cage closes.
        const P hand=f<6?P{81,-99}:P{97,-183};
        for(int j=-1;j<=1;++j)
        {
            const P post{233+104.f*j,cue.dy-16},curve{169+21.f*j,-67-165*std::sin(3.14f*u)};
            const float m=Sat(f/5.f),alpha=1-Ease((u-.5f)*2);
            Ribbon(hand,curve,post,2.7f,Iris.Fade(alpha),Lilac.Fade(alpha),m);
            Flare(Bezier(hand,curve,post,m),11,1.48f,Lilac,alpha);
        }
    }
    else if(who==4)
    {
        const P p=cue.dy>0?P{52,-226}:P{101,-161};
        Cross(p,31,1.57f,a);
        for(int j=0;j<6;++j)
        {
            const P q=p+P{57+18.f*j,-221+21.f*j}*t;
            Gem(q,11*a,1.9f,Sky.Fade(a),Gold.Fade(a));
            Edge(p,q,.4f,2,Sky.Fade(0),Ivory.Fade(a));
        }
    }
    else if(who==6)
    {
        const P p{67,-201};
        Flare(p,61*a,-.45f,Ivory,a);
        Blade(p,p+P{100,-355}*t,17*a,Garnet.Fade(0),Honey.Fade(a));
    }
    else
    {
        // Ink hand seal, followed by a fan of steel vanishing into the rain.
        const P p=cue.dy>0?P{106,-111}:P{82,-66};
        for(int j=-2;j<=2;++j)
        {
            const P v=Axis(-1.28f+.16f*j);
            const float n=Sat((f-.86f*std::abs(j))/10);
            const P q=p+v*(407*Sq(n));
            Blade(q-v*79,q,7,Ruby.Fade(0),Pearl.Fade(1-n));
            Edge(p,q,.4f,1.7f,Ice.Fade(0),Ice.Fade(1-n));
        }
        for(float s:{-1.f,1.f})
            Ribbon(p+P{64*s,-130},p+P{-89*s,34},p+P{89*s,0},9*a,Garnet.Fade(0),Ruby.Fade(a));
        Flare(p,38,-.27f,Ice,a);
    }
}

// Included in AshShow::Artist. Keep the leading edge, warning ring and
// live area registered to the same world coordinates as the projectile.
void Alternate()
{
    const int who=cue.variant;
    const Color ink[]={Ruby,Amber,Jade,Orchid,Honey,Ruby,Honey};
    const Color light[]={Blush,Ivory,Ice,Lilac,Ivory,Pearl,Ivory};
    const Color c=ink[who],h=light[who],dark=Obsidian();
    if(cue.style==Art::AltRelease){ AltRelease(who); return; }
    if(cue.style==Art::AltCharge)
    {
        const float u=cue.dx, r=17+61*Sq(1-u);
        if(who==0)
        {
            for(int j=0;j<4;++j)
            {
                const P q=Axis(Turn*j/4+2*u)*r+P{0,-15*Sq(u)};
                ArcFlash(q,{},23,2,Ruby.Fade(u),51*j+int(f));
                StormBat(q,20,u*5+j,u);
            }
        }
        else if(who==1)
        {
            Disc({},r*.47f,Garnet.Fade(u),Amber.Fade(u));
            for(int j=0;j<10;j++)
            {
                const P d=Axis(Turn*j/10+1.6f*u);
                Blade(d*(r*1.77f),d*(r*.47f),7*u,c.Fade(0),h);
            }
        }
        else if(who==2)
        {
            Gear({},r,r,u*2,12,Steel.Fade(u),Ice.Fade(u));
            for(int j=0;j<3;j++)ArcFlash(Axis(u+j*2.f)*r,{},17,2,Jade.Fade(u),84+j+int(f/3));
        }
        else if(who==3)
        {
            for(int j=-1;j<=1;++j)
            {
                const P p{j*r,-r},q{-j*r,r};
                Edge(p,q,1.6f,.9f,h.Fade(u),c.Fade(u));
                Gem(p,7,1.57f,Iris.Fade(u),h.Fade(u));
            }
        }
        else if(who==4)
        {
            Seal({},r,r,-u,Sky.Fade(u),Gold.Fade(u),8);
            Cross({},32,1.57f,u);
        }
        else
        {
            for(int j=0;j<3;j++)
            {
                const float a=Turn*j/3+u*3;
                Orbit({},r,r,a,1.83f,4,c.Fade(u));
                Blade(Axis(a-1.3f)*r,Axis(a)*r,7,dark.Fade(u),Ice.Fade(u));
            }
        }
        Glow({},56*u,31*u,c.Fade(.48f));
        Flare({},28*u,-.17f,h,u);
        return;
    }
    const bool spent=cue.style==Art::AltBreak;
    const float fade=spent?Sq(1-Sat(f/14)):1;
    const float w=cue.dx,z=cue.dy;
    const auto clock=AshAlt::Get(who);
    const float ready=clock.tell?Sat((f+1)/clock.tell):1;
    if(spent)
    {
        if(cue.empowered)for(int j=0;j<19;++j)
        {
            const P d=Axis(Turn*Sample(231+j));
            const P q=d*((.45f+.7f*Sample(189+j))*(30+146*Out(f/15)));
            Blade(q-d*48,q,7*fade,c.Fade(0),h.Fade(fade));
        }
        Glow({},129,133,c.Fade(.34f*fade));
        if(who==1)
        {
            // The ten gold beads break outwards while the red sun contracts.
            for(int j=0;j<10;++j)
            {
                const float a=Turn*j/10+f*.041f;
                const P d=Axis(a),q=d*(61+98*Out(f/14));
                Ribbon(d*42,q-d.Perp()*51,q,17*fade,Scarlet.Fade(0),Gold.Fade(fade));
                Disc(q,6*fade,Gold.Fade(fade),Orange.Fade(fade));
            }
            Orbit({},88+7*f,88+7*f,f*.04f,Turn,8*fade,Gold.Fade(fade));
            return;
        }
        if(who==2)
        {
            Gear({0,35},97+9*f,21+2*f,f*.1f,23,Steel.Fade(fade),Jade.Fade(fade));
            for(int j=0;j<7;j++)
            {
                const float x=162*Sample(77+j)-80;
                const P src{x,41},tip{x*1.8f,41-174*Sample(88+j)*Out(f/14)};
                ArcFlash(src,tip,19,3*fade,Jade.Fade(fade),461+j+int(f/2));
                Blade(src,tip,11*fade,Copper.Fade(0),Gold.Fade(fade));
            }
            return;
        }
    }
    if(who==6)
    {
        // The seal stays on the floor under the opponent's original position.
        const P foot{0,164};
        Seal(foot,88,15,-.07f*f,Honey.Fade(fade),Ivory.Fade(fade),12);
        const float drop=spent?1.f:Out(Sat((f-9)/5)), k=spent?fade:1;
        for(int j=-1;j<=1;++j)
        {
            const float x=j*62.f;
            const P tip{x,161-(1-drop)*(381+53.f*std::abs(j))};
            // Three rose seals cast shafts of light. Only the duelist carries steel.
            const P rose=tip-P{0,310};
            Edge(rose,tip,15*k,8*k,Ruby.Fade(.64f*k),Ivory.Fade(.72f*k));
            Edge(rose,tip,3*k,.7f,Ivory.Fade(k),Pearl.Fade(k));
            for(int petal=0;petal<5;++petal)
                Orbit(rose,24*k,9*k,0,Turn,2.f*k,Honey.Fade(k),f*.06f+Turn*petal/5,24);
            Gem(rose,10*k,1.57f,Ruby.Fade(k),Ivory.Fade(k));
            Flare(tip,(12+30*drop)*k,-.28f,Honey,k);
            if(drop>0)Glow(tip-P{0,155},26,161,Ruby.Fade(.39f*k*drop));
        }
        return;
    }
    if(who==0)
    {
        Bloodstorm();
        return;
    }
    if(who==1)
    {
        // A rotating corona around a dark sun, with a trailing ribbon of fire.
        const float a=f*.121f;
        const float tail=Out(f/10);
        // The oldest sparks trail behind the advancing wavefront.
        for(int j=0;j<17;++j)
        {
            const float u=std::fmod(f*.067f+Sample(431+j),1.f);
            const P q{-36-tail*u*(162+134*Sample(j)),(Sample(54+j)-.5f)*(131+87*u)};
            Blade(q+P{-71,3},q,4*(1-u),Orange.Fade(0),Ivory.Fade(1-u));
        }
        for(int j=0;j<9;j++)
        {
            const float y=(j-4)*17.f;
            const P q{-76-tail*(98+154*Sample(81+j)),y*.85f+26*std::sin(a+j)};
            Ribbon(q,{-115,y*1.67f},{17,y},41,Scarlet.Fade(.11f),Orange);
        }
        Glow({},145,134,Orange.Fade(.23f));
        Disc({},w*.83f,Garnet,Orange,32);
        for(int j=0;j<10;++j)
        {
            const P d=Axis(a+Turn*j/10);
            const P n=d.Perp();
            const float length=92+11*std::sin(j*3.61f+f*.33f);
            Ribbon(d*49-n*37,d*98-n*39,d*length+n*40,28,Scarlet,Amber);
            Blade(d*58-n*33,d*length+n*41,13,Orange,Gold);
            Disc(d*71,7,Garnet,Orange);
            Orbit(d*71,6,6,a,Turn,2,Ivory);
            Gem(d*59,7,a+Turn*j/10,Honey,Ivory);
        }
        Seal({},w*.65f,z*.65f,-a,Honey,Ivory,10);
        Disc({},49,dark,Garnet,28);
        Disc({},36,Amber,Orange,24);
        Disc({-12,-6},32,dark,Garnet,24);
        Orbit({},44,44,a,Turn,4,Pearl);
        Flare({26,18},26,a*.23f,Honey,1);
        Comets({},17,103,f,Honey,Ivory);
        return;
    }
    if(who==2)
    {
        // Sequential piston teeth with a bright, jumpable low leading edge.
        const P ground{0,z};
        Glow(ground,165,24,Jade.Fade(.38f));

        Edge(ground+P{-192,0},ground+P{w+11,0},1,5,Steel.Fade(0),Ice);
        for(int j=0;j<9;++j)
        {
            const float t=std::fmod(f*.066f+j/9.f,1.f);
            const float y=(2*z+6)*std::sin(3.14159f*t);
            const P b=ground+P{w-2*w*t-12,0},tip=b+P{23,-y};
            Tri(b+P{-19,0},b+P{11,0},tip,dark,Steel,Jade);
            Tri(b+P{11,0},b+P{28,0},tip,dark,Steel,Copper);
            Edge(b+P{11,0},tip,2.5f,.9f,dark,Steel);
            Edge(b+P{-19,0},tip,4,1.7f,Steel,Ice);
            const P rail=tip*.64f+b*.36f;
            Edge(rail+P{-7,2},rail+P{7,-3},2,2,Copper,Gold);
            if(j%3==0)ArcFlash(rail,b+P{-43,-6},15,2,Jade,573+j+int(f/2));
            Blade(tip+P{-66,13},tip,5,Ice.Fade(0),Pearl);
        }
        for(int j=0;j<12;++j)
        {
            const float t=std::fmod(Sample(502+j)+f*.049f,1.f);
            const P q=ground+P{47-232*t,-(31+84*Sample(311+j))*4*t*(1-t)};
            Gem(q,8*(1-t),t*5,Steel,Jade);
            Edge(q+P{28,8},q,0,2,Copper.Fade(0),Amber);
        }
        return;
    }
    const float rx=spent?(who==3?127.f:who==4?101.f:142.f):w;
    const float ry=spent?(who==3?146.f:who==4?239.f:167.f):z;
    const P floor{0,ry-3};
    const float stage=spent?1:ready;
    Glow(floor,rx*1.24f,35,c.Fade(.46f*fade));
    if(who==4)Seal(floor,rx,18,f*.056f,c.Fade(fade),h.Fade(fade),12);
    else if(who==3)
    {
        for(int j=0;j<5;j++)
        {
            const float rot=j*Turn/5+f*.035f;
            const P p=Axis(rot),q=Axis(rot+.4f*Turn);
            Edge(floor+P{p.x*rx,p.y*22},floor+P{q.x*rx,q.y*22},2,1.4f,c.Fade(fade),h.Fade(fade));
        }
        Orbit(floor,rx,22,-f*.04f,Turn,3,c.Fade(fade));
    }
    else
    {
        Edge(floor-P{rx,0},floor+P{rx,0},2,2,Blush.Fade(fade),Ruby.Fade(fade));
        for(float x:{-1.f,1.f})
            for(int i=0;i<3;i++)
            {
                const P q=floor+P{x*(rx-12-13*i),0};
                for(float y:{-1.f,1.f})Blade(q,q+P{x*11,y*7},3,c.Fade(fade),Pearl.Fade(fade));
            }
    }
    Orbit(floor,rx*(1.02f-.8f*stage),13,-f*.17f,Turn,2.4f,h.Fade(fade));
    for(float side:{-1.f,1.f})
    {
        const P foot=floor+P{side*rx,0};
        Gem(foot,9,1.57f,c.Fade(fade),h.Fade(fade));
        Edge(foot,foot+P{0,-1.88f*ry},2,0,c.Fade(.92f*fade),h.Fade(0));
    }
    if(who==3)
    {
        // Crossing thorn vines close like the ribs of a birdcage.
        const float grow=spent?1-.42f*Out(f/14):Ease(stage);
        const P spool{0,-ry+12+8*std::sin(f*.12f)};
        for(float i:{-1.f,1.f})
        {
            const P d{66,i*12};
            Edge(spool-d,spool+d,5,6,dark.Fade(fade),Iris.Fade(fade));
            Edge(spool-d-P{0,3},spool+d-P{0,3},1.2f,2,Lilac.Fade(fade),Orchid.Fade(fade));
            for(float j:{-1.f,1.f})
            {
                const P knot=spool+d*j;
                const P foot=floor+P{j*(96+i*23),i*11};
                Gem(knot,8,1.57f,Orchid.Fade(fade),Lilac.Fade(fade));
                const P pull=knot*(1-grow)+foot*grow;
                Edge(knot,pull,1.1f,1.7f,Lilac.Fade(fade),Orchid.Fade(fade));
                Flare(knot,12,.33f,Lilac,fade);
            }
        }
        for(int j=0;j<7;++j)
        {
            const float a=Turn*j/7+f*.046f;
            const P root=floor+P{rx*std::cos(a),11*std::sin(a)};
            const P bend{157*std::cos(a+1.51f),-54};
            const P tip{31*std::cos(a+3.14f),-ry};
            const Color vine=(std::sin(a)<0?Iris:Orchid).Fade(.86f*fade);
            Ribbon(root,bend,tip,11,dark.Fade(fade*.84f),vine,grow);
            for(float u:{.19f,.40f,.60f,.81f})
            {
                const P q=Bezier(root,bend,tip,u*grow);
                const P d=Axis(a+3*u-1.57f);
                Blade(q,q+d*(23*grow),9,vine,Lilac.Fade(fade));
            }
            Gem(Bezier(root,bend,tip,grow),8,a,vine,h.Fade(fade));
        }
        if(grow>.72f)Seal({0,-ry+8},38,15,-f*.08f,Iris.Fade(fade),Lilac.Fade(fade),6);
        Comets({},18,134,f,Orchid,Lilac,fade);
    }
    else if(who==4)
    {
        const bool burst=spent || clock.Live(cue.age);
        const P crown{0,-129};
        const float a=spent?.64f:f*.043f;
        // A rose window hangs between twin chains. It opens into gold rain.
        for(float side:{-1.f,1.f})
        {
            const P hook=crown+P{side*43,42};
            Chain(hook,hook+P{side*50,194},stage,.76f*fade);
            Ribbon(floor+P{side*rx,0},crown+P{side*125,-18},crown+P{0,-94},
                   6,Sky.Fade(.05f),Ivory.Fade(fade),stage);
        }
        for(int j=0;j<8;++j)
        {
            const P d=Axis(Turn*j/8-a);
            const P p=crown+d*36;
            Orbit(p,29,13,0,Turn,2,Sky.Fade(fade),Turn*j/8-a,18);
            Gem(crown+d*55,10,Turn*j/8-a,Sky.Fade(fade),Gold.Fade(fade));
        }
        Seal(crown,69,69,a,Amber.Fade(fade),Ivory.Fade(fade),12);
        Seal(crown,52,52,-a,Gold.Fade(fade),Pearl.Fade(fade),8);
        for(float side:{-1.f,1.f})
            Blade(crown,crown+P{67*side,0},11,Amber.Fade(fade),Pearl.Fade(fade));
        Blade(crown+P{0,-60},crown+P{0,106},14,Honey.Fade(fade),Pearl.Fade(fade));
        Edge(floor,crown,1+stage*4,1,Gold.Fade(fade),Pearl.Fade(fade));
        if(!burst)return;
        Glow({},123,357,Honey.Fade(.31f*fade));
        for(int j=-5;j<=5;j++)
        {
            const P foot=floor+P{j*18.f,0};
            const float width=(j==0?24.f:3+10*Sample(67+j))*fade;
            Edge(foot,foot+P{0,-528},width,width*.62f,Ivory.Fade(fade),Amber.Fade(.08f*fade),true);
            Flare(foot+P{0,-std::fmod(31*f+398*Sample(92+j),460.f)},25,1.57f,Ivory,fade);
        }
        Flare(floor,117,0,Ivory,fade);
        Comets({},27,136,f,Gold,Ivory,fade,1.75f);
    }
    else
    {
        // Three staggered curtains of ring-pommel kunai. All tips meet the road
        // together on a volley tick. Leave a short row of planted blades.
        // Thin lacquered rift and crossing wake high above the impact line.
        const P slit{0,-ry-32};
        const float open=spent?fade:Out((f+1)/4);
        for(int j=0;j<3;j++)
        {
            const float s=j%2?1.f:-1.f;
            const P front=slit+P{166*s*open,-9-13.f*j};
            const P end=slit+P{-167*s*open,-27+12.f*j};
            Ribbon(front,slit+P{0,18*std::sin(f*.26f+j)},end,19*open,
                   dark.Fade(fade),j==1?Ruby.Fade(fade):Ice.Fade(fade*.73f));
        }
        for(int volley=0;volley<3;++volley)
        {
            const float t=(spent?clock.life+f:f)-clock.tell-volley*AshAlt::VolleyGap;
            if(t < -12 || t>12)continue;
            const float a=Sat((12+t)/4)*Sat((12-t)/7);
            const float fall=Sat((12+t)/12);
            for(int j=-3;j<=3;++j)
            {
                const float side=volley==1?-1.f:1.f;
                const P d{side*.25f,.968f},n=d.Perp();
                const float len=(338+67*Sample(45+j+volley*10))*(1-fall*fall);
                const P q=floor+P{j*41.f+8*(volley-1),-4}-d*len;
                const P grip=q-d*29,ring=q-d*47;
                const Color lit=(volley==1?Ice:Blush).Fade(a),body=dark.Fade(a);
                Edge(ring-d*106,grip,.15f,4,(volley==1?Ice:c).Fade(0),lit);
                Ribbon(ring,ring-d*15+n*(13*std::sin(f*.75f+j)),ring-d*28-n*6,6,Ruby.Fade(a),Garnet.Fade(a));
                Tri(q,grip+n*7,grip,lit,body,Pearl.Fade(a));
                Tri(q,grip,grip-n*7,Pearl.Fade(a),body,body);
                Edge(grip,ring,3,2,Garnet.Fade(a),Ruby.Fade(a));
                Edge(grip+n*7,q,1.7f,.4f,Ice.Fade(a),Pearl.Fade(a));
                Edge(grip-n*7,q,1.2f,.4f,Sky.Fade(a),Pearl.Fade(a));
                Orbit(ring,5,5,0,Turn,1.8f,lit,0,9);
                if(t>=0)Orbit(q,3+2*t,2+.53f*t,0,Turn,1.5f,lit.Fade(Sat(1-t/10)));
                if(t>=0)Flare(q,29,-1.3f,lit,Sat(1-t/6));
            }
        }
    }
}
