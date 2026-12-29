#pragma once

// Simulation-side event records. The renderer samples the records without
// mutating them or consuming gameplay random numbers. Local +x faces out
// from the defender, local +y points down. World positions stay in XZ.
namespace AshImpact
{
    enum class Kind : unsigned char
    {
        Guard, LowGuard, AirGuard, Barrier, Armor, Strike, Counter, Finish,
        Grip, Slam, Wall, Landing, Dash, AirStep, Cancel, Restore
    };
    struct Color
    {
        float r,g,b,a;
        Color Fade(float amount) const {return {r,g,b,a*amount};}
    };
    struct Burst
    {
        Kind type=Kind::Strike;
        float worldX=0,worldZ=0;
        int sign=1;
        float power=1;
        Color ink{1,.18f,.05f,1};
        int age=0;
        unsigned int seed=0;
        // Signed screen-space distance between the guard centre and the blow.
        float offset=0;
        bool projectile=false;
        int Lifetime() const
        {
            switch(type)
            {
                case Kind::Finish: return 35;
                case Kind::Slam: return 30;
                case Kind::Dash: return 14;
                case Kind::Landing: return 18;
                case Kind::Grip: return 13;
                default: return 24;
            }
        }
    };
    struct Track
    {
        static constexpr int Capacity=8;
        Burst events[Capacity]{};
        Burst guard;
        int count=0;
        unsigned int serial=0;
        void Tick()
        {
            if(guard.age<120) ++guard.age;
            int write=0;
            for(int i=0;i<count;i++)
            {
                Burst& e=events[i];
                if(++e.age<e.Lifetime()) events[write++]=e;
            }
            count=write;
        }
        void Add(Burst event)
        {
            // Keep the newest contact clear in crowded multi-projectile frames.
            // A second guard releases the previous field but retains its debris.
            const bool guarding=event.type<=Kind::Barrier;
            for(int i=0;i<count;++i)
            {
                auto& prior=events[i];
                if(prior.type<=Kind::Barrier && guarding && prior.age<12)
                    prior.age=12;
                if(prior.type==Kind::Landing && event.type==Kind::Slam) prior.age=17;
            }
            if(count==Capacity)
            {
                for(int i=1;i<Capacity;i++) events[i-1]=events[i];
                --count;
            }
            event.seed=++serial*0x9e3779b9u;
            if(event.type<=Kind::AirGuard) guard=event;
            events[count++]=event;
        }
    };
}

