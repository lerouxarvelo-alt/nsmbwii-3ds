#pragma once
mw_pre(0x0047D550)
void iceLayout(m2d::EmbedLayoutBase_c* layout) {
    if(!layout || !layout->layout.rootPane)return;
#if TWIN_MAP
    campaign::layout(layout);
#endif
    bool fenced=false;
    auto beforeEdit=[&]() {
        if(!fenced) {dynamicgfx::finishDraws();fenced=true;}
    };
    auto show=[&](nw::lyt::Pane* pane,bool visible) {
        if(!pane || bool(pane->flag&1)==visible)return;
        beforeEdit();
        pane->flag=(pane->flag&~1u)|unsigned(visible);
        layout->isCmdListDirty=true;
    };
    if(layout->layout.layoutSize.x==400.f && ScCourseSelect::instance) {
        if(auto* ice=layout->getPane("MapBoxIce")) {
            const Form f=pocket.stored;
            show(ice,f==outfit::Ice);
            show(layout->getPane("MapBoxPeng"),f==outfit::Penguin);
            show(layout->getPane("MapBoxProp"),f==outfit::Propeller);
            if(f!=outfit::Plain) {
                show(layout->getPane("T_Item_00"),false);
                show(layout->getPane("T_ItemS_00"),false);
            }
        }
        return;
    }
    if(!ScCourse::instance() || layout->layout.layoutSize.x!=320.f)return;
    // Use the native reserve window's own parent, pose and entrance
    // animation. A regular item always gets its own native picture back.
    if(auto* ice=layout->getPane("BoxIce")) {
        Form f=pocket.display();
        show(ice,f==outfit::Ice);
        show(layout->getPane("BoxIceS"),f==outfit::Ice);
        show(layout->getPane("BoxPeng"),f==outfit::Penguin);
        show(layout->getPane("BoxPengS"),f==outfit::Penguin);
        show(layout->getPane("BoxProp"),f==outfit::Propeller);
        show(layout->getPane("BoxPropS"),f==outfit::Propeller);
        show(layout->getPane("P_Item_00"),f==outfit::Plain);
        show(layout->getPane("P_ItemS_00"),f==outfit::Plain);
        return;
    }
    if(!session||!TWIN_PICKER)return;
    picker_layout::show(layout,campaign::anyItem(),picker);
}
