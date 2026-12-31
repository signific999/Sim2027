// This adviser is independent of the renderer and the flight integrator.
for(Body body:{Body::Jupiter,Body::Saturn,Body::Uranus,Body::Neptune}){
    auto column=nav::giantColumn(body);
    double radius=bodyRadius(body),mu=radius*radius*surfaceGravity(body);
    double capture=nav::capture(int(body));
    double energy=-mu/(2*capture);
    double h=column.crossing(radius,mu,energy,32000.);
    if(!nav::gas(int(body))||column.scale<=0||column.pressure(0)!=100000.||
       abs(column.density(column.scale)*std::exp(1.)-column.rhoBar)>1e-9||
       !(h>0&&h<capture-radius)||column.q(h-1,radius,mu,energy)<=32000||
       column.q(h,radius,mu,energy)>32000||
       column.q(capture-radius,radius,mu,energy)>.01||
       column.crossing(radius,mu,energy,16000.)<=h||
       column.crossing(radius,mu,0.,32000.)<=h)
        throw runtime_error("Giant atmosphere load envelope");
    cout<<"Advisory "<<bodyNames[int(body)]<<" 32 kPa at capture energy "<<h<<" m"<<endl;
}
if(nav::giantColumn(Body::Earth).scale||nav::giantColumn(Body::Titan).scale)
    throw runtime_error("Unexpected giant column");
